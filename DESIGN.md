# Gitlite 设计文档

## 1. 总体结构

实现分为四层：

| 层 | 类 | 职责 |
| --- | --- | --- |
| 命令层 | `Gitlite` | 实现各命令的检查顺序、输出与工作目录操作 |
| 入口层 | `SomeObj` | 保持题目给定接口不变，每个方法构造一个 `Gitlite` 并转发 |
| 持久化层 | `Repository`、`ObjectStore`、`RefStore`、`Index`、`IgnoreRules` | 管理 `.gitlite` 中的对象、引用、暂存区和忽略规则 |
| 算法层 | `MergeEngine`、`DiffEngine`、`Commit` | 合并、行级 diff 与提交对象的序列化 |

`Repository` 是持久化层的组合根，持有 `ObjectStore`、`RefStore`、`Index`、`IgnoreRules` 四个成员。所有命令都通过 `Repository` 读取或写入仓库，不直接拼接 `.gitlite` 内部路径。

## 2. `.gitlite` 目录与持久化格式

```text
.gitlite/
├── HEAD
├── refs
├── objects/
│   ├── blobs/<sha1>
│   └── commits/<sha1>
└── index/
    ├── add/<filename>
    └── remove/<filename>
```

### 2.1 `HEAD`

只保存当前分支名，例如 `master\n`。`checkout` 切换分支时改写该文件；`reset`、`commit` 不改变它，只移动当前分支引用。

### 2.2 `refs`

所有引用保存在一个按 key 排序的文本文件中，每行：

```text
heads/<branch> <commit-id>
tags/<tag> <commit-id>
remotes/<branch> <commit-id>
```

使用单文件而不是 `refs/heads/...` 的目录树，是为了避免远程名 `origin` 与远程跟踪分支 `origin/master` 在物理文件系统上形成“同名文件与目录”的冲突。逻辑上的命名空间仍由 key 前缀区分。

`RefStore` 在构造时读入内存，`set`/`remove` 后立即重写整个文件。提交 ID 均为 40 位十六进制字符串。

### 2.3 对象

`objects/blobs/<sha1>` 直接保存文件原始字节，不做任何编码，因此 CRLF、空文件、末尾无换行等细节都可以原样恢复。

`objects/commits/<sha1>` 保存提交的规范化文本。提交对象格式为：

```text
gitlite-commit 1
timestamp <epoch-seconds>
parents <k>
p <parent-id>          （k 行）
files <n>
f <name-length> <blob-id>
<name-bytes>
...                    （n 组，按文件名排序）
message <message-length>
<message-bytes>
```

文件名使用“长度 + 原始字节 + 换行”记录，因此文件名中可以包含空格，不依赖分隔符转义。提交 ID 是上述文本的 SHA-1；写入时若对象已存在则跳过，天然完成去重。时间只保存 epoch 秒，输出日志时才用 `strftime` 格式化为本地时间，避免把时区格式写入对象而影响确定性。

所有 `std::map` 的遍历顺序都是字典序；没有使用 `unordered_map` 作为持久化顺序来源。

### 2.4 暂存区

`index/add/<filename>` 的内容是待添加 blob 的 ID；`index/remove/<filename>` 是空文件，表示待删除。用“目录 + 文件名”而不是单文件加转义，可以正确处理含空格等字符的合法文件名，同时保持 `add` 与 `remove` 的互斥：

- `stageAdd` 写入 add 标记并删除同名 remove 标记；
- `stageRemove` 写入 remove 标记并删除同名 add 标记；
- `unstage` 同时删除两者；
- `clear` 删除整个 `index` 目录，下一次写入时由 `Utils::writeContents` 自动重建父目录。

### 2.5 忽略规则

`.gitliteignore` 位于工作区根目录，不复制进 `.gitlite`；每次命令启动时由 `IgnoreRules` 读取。规则按行处理，去除 CRLF 的 `\r`，跳过空行和 `#` 注释，支持 `!` 取反、开头 `/` 表示根目录、`\` 转义、`*` 与 `?` 通配。匹配使用动态规划做完整文件名的 glob 匹配，按“最后一条匹配规则生效”决定是否忽略。由于 Gitlite 是扁平工作区，不需要处理目录层级。

## 3. 关键类说明

### 3.1 `Commit`

- `timestamp`：提交时间，epoch 秒；
- `parents`：父提交 ID，普通提交 1 个，合并提交 2 个，初始提交 0 个；
- `files`：文件名到 blob ID 的完整快照；
- `message`：提交信息；
- `id`：读入或写入后由对象存储补充的提交 ID。

`serialize` 生成第 2.3 节的格式；`parse` 用计数和长度逐段读取，文件名字节按长度精确截取，因此不依赖换行分隔文件名。`abbrev` 返回前 7 个字符，用于 `log`/`show` 的 `Merge:` 行。

### 3.2 `ObjectStore`

以内容寻址保存 blob 与 commit。`writeBlob` 返回 SHA-1 并在对象不存在时落盘；`writeCommit` 先序列化、计算 ID、回填 `commit.id`，再按需写入。`allCommitIds` 扫描 `objects/commits` 并排序，供 revision 前缀解析使用。

### 3.3 `RefStore`

内存中维护 `key -> commit-id` 的 `std::map`。`resolveRevision` 的规则是：

1. 若存在同名标签，直接返回标签目标；
2. 否则在所有提交 ID 中找以参数为前缀的提交，返回字典序最小的一个。

`resolveBranch` 先查 `heads/<name>`，再查 `remotes/<name>`，因此本地分支优先于同名远程跟踪分支。

### 3.4 `Index`

提供 `adds()`、`removes()`、`hasAdd`、`hasRemove`、`stageAdd`、`stageRemove`、`unstage`、`empty`、`clear`。读取标记目录时只接受普通文件并排序，保证 `status` 与提交快照的顺序稳定。

### 3.5 `Repository`

- `init`：创建对象、暂存区目录，写入内容固定的 initial commit（时间 0、消息 `initial commit`、空文件快照），建立 `heads/master` 与 `HEAD=master`；
- `headName` / `setHeadName`：读写 `HEAD`；
- `headCommitId`：先按 `heads/<HEAD>` 查找，再按 `remotes/<HEAD>` 查找；
- `currentFiles`：当前提交的完整文件快照；
- `workFiles` / `workFileExists` / 读写删除工作文件：只处理工作区根目录的普通文件；
- `reachableCommits`：从所有本地分支、远程跟踪分支和标签出发，沿全部父引用 BFS；
- `formatDate`：用 `strftime("%a %b %d %H:%M:%S %Y %z")` 输出日志日期。

### 3.6 `MergeEngine`

`findSplitPoint`：先对当前提交做深度优先遍历收集全部祖先（包含自身），再从给定分支头做广度优先遍历，按每个提交父引用的存储顺序入队，第一个出现在祖先集合中的提交就是分割点。这满足 criss-cross 历史下“多个最近公共祖先”的确定性选择规则。

`plan` 不直接修改工作区，而是返回：

- `files`：合并后的完整快照；
- `writes`：本次合并实际需要写入的路径及 blob ID；
- `deletes`：本次合并实际需要删除的路径；
- `conflict`：是否出现冲突。

对每个路径比较 base、ours、theirs 的“存在性 + blob ID”：

1. 两边都不存在：结果不存在（覆盖“两边都删除”的规则）；
2. 两边都存在且 ID 相同：保持该版本；
3. 只有 given 分支相对 base 改变：取 given 版本；
4. 只有当前分支相对 base 改变：保持当前版本；
5. 两边都未改变：保持 base/当前版本；
6. 其余情况视为冲突：生成
   `<<<<<<< HEAD`、ours 内容、`=======`、theirs 内容、`>>>>>>>` 的冲突文件；
   若某一侧被删除则对应内容为空；若内容末尾没有换行，会先补一个换行；冲突内容作为新 blob 写入对象库。

`plan` 还遵循“最小工作区改动”：只有结果版本与当前版本不同、当前不存在而结果存在、或结果为冲突时才写入；只有当前存在而结果不存在时才删除。因此规则 2、3、7 中与合并无关的未暂存修改不会被覆盖，规则 3、7 中重新出现的同名文件可以保持为未跟踪文件。

### 3.7 `DiffEngine`

1. 将内容按字节 `\n` 切行，并为每一行记录是否以换行符结尾；末尾只有 `\r` 不算换行。
2. 对旧、新行序列求后缀 LCS 动态规划。回溯时若删除与添加的 LCS 长度相同，优先选择删除旧行（`dp[i+1][j] >= dp[i][j+1]`），从而得到唯一输出。
3. 把连续变更按“相邻变更之间不超过 6 个未修改行”分组；每组前后各取最多 3 行上下文。
4. 输出 `diff --gitlite a/... b/...`、`---`/`+++`（不存在的一侧写 `/dev/null`）和 `@@ -旧起始,旧行数 +新起始,新行数 @@`。某侧行数为 0 时起始行写 0。
5. 每个变更行保留原始字节；若该行没有末尾换行，在其后额外输出 `\ No newline at end of file`。

`diffWorktree` 只遍历旧提交跟踪的文件，因此工作区新增的未跟踪文件不会出现在 `diff` 中；被删除的跟踪文件会以 `/dev/null` 作为新侧输出。`diffSnapshots` 取两个提交文件名的并集。

### 3.8 `Gitlite`

`Gitlite` 组合一个 `Repository`，实现全部命令。错误统一通过 `fail` 调用 `Utils::exitWithMessage`，保证消息后带一个换行并以 0 退出。

主要流程：

- `add`：先检查文件存在；若当前提交已跟踪且内容相同，清除全部暂存状态；若未跟踪、未暂存且被忽略，则静默返回；否则写入 blob 并暂存。
- `commit`：先检查空消息；用当前提交快照应用 removes 与 adds，判断是否真的有变化；无变化时不清理暂存区直接报错；否则以当前头提交为父提交生成新提交、移动当前分支引用并清空暂存区。
- `rm`：已暂存添加但未被当前提交跟踪时只取消暂存；当前提交跟踪时标记待删除并删除工作文件；否则报“无理由删除”。
- `checkout` 分支：解析本地/远程分支；拒绝当前分支；检查目标文件中会被覆盖的未跟踪文件；写入目标版本、删除当前提交独有的文件、清空暂存区、最后更新 HEAD。文件形式只覆盖指定文件，不动暂存区。
- `reset`：解析 revision，检查未跟踪冲突，执行同样的工作区检出，然后移动当前分支引用；HEAD 不变。
- `merge`：按“暂存区非空 → 分支存在 → 自身合并”的顺序检查；计算分割点后处理祖先、快进、普通合并；普通合并先做未跟踪检查，再写/删实际变化的路径，最后无论是否有文件变化都创建双父合并提交。
- `show`：先用统一日志格式输出提交，再与第一父提交做快照 diff；初始提交只输出日志条目。
- `global-log`：对全部可达提交按 `(-timestamp, id)` 排序输出。
- `status`：依次输出分支、暂存添加、暂存删除、未暂存修改、未跟踪文件五个部分，每部分之间一个空行；分支星号不参与排序。对“当前提交跟踪、已暂存删除、又重新创建”的文件同时归入 Removed 和 Untracked，并且不受 ignore 规则隐藏。

## 4. 关键边界与检查顺序

- `commit` 的空消息优先于“无变化”；
- `merge` 的“已有暂存操作”优先于分支不存在、自身合并和未跟踪文件检查；
- `checkout`/`reset` 先完成所有未跟踪检查再修改工作区，保证失败时工作区不变；
- 合并只写入/删除规则判定为本次合并真正需要改变的路径，保留无关的未暂存修改；
- 两边都删除同一路径时不产生冲突，也不删除工作区中重新出现的同名文件；
- ignore 规则不会让已跟踪文件变成未跟踪，也不会阻止已跟踪文件的修改/删除出现在 `status` 中；
- 引用写入、对象读取和状态输出都使用有序容器，保证相同输入产生相同结果。

## 5. 构建

`CMakeLists.txt` 设置 C++17，创建 `build/gitlite` 目标，并在 POST_BUILD 阶段复制为仓库根目录的 `code`，保留题目给定的 ACMOJ 配置。实现范围为基础功能与 diff/show Bonus；remote 相关方法保留为空实现。