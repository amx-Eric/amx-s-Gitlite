#include "../include/SomeObj.h"

#include "../include/Gitlite.h"

SomeObj::SomeObj() {}

void SomeObj::init() {
    Gitlite().init();
}

void SomeObj::add(const std::string& filename) {
    Gitlite().add(filename);
}

void SomeObj::commit(const std::string& message) {
    Gitlite().commit(message);
}

void SomeObj::rm(const std::string& filename) {
    Gitlite().rm(filename);
}

void SomeObj::log() {
    Gitlite().log();
}

void SomeObj::globalLog() {
    Gitlite().globalLog();
}

void SomeObj::listTags() {
    Gitlite().listTags();
}

void SomeObj::tag(const std::string& name) {
    Gitlite().tag(name);
}

void SomeObj::tag(const std::string& name, const std::string& revision) {
    Gitlite().tag(name, revision);
}

void SomeObj::status() {
    Gitlite().status();
}

void SomeObj::branch(const std::string& name) {
    Gitlite().branch(name);
}

void SomeObj::rmBranch(const std::string& name) {
    Gitlite().rmBranch(name);
}

void SomeObj::checkoutBranch(const std::string& branch) {
    Gitlite().checkoutBranch(branch);
}

void SomeObj::checkoutFile(const std::string& filename) {
    Gitlite().checkoutFile(filename);
}

void SomeObj::checkoutFileInCommit(const std::string& revision,
                                   const std::string& filename) {
    Gitlite().checkoutFileInCommit(revision, filename);
}

void SomeObj::reset(const std::string& revision) {
    Gitlite().reset(revision);
}

void SomeObj::merge(const std::string& branch) {
    Gitlite().merge(branch);
}

void SomeObj::addRemote(const std::string& name, const std::string& path) {
    Gitlite().addRemote(name, path);
}

void SomeObj::rmRemote(const std::string& name) {
    Gitlite().rmRemote(name);
}

void SomeObj::push(const std::string& remote, const std::string& branch) {
    Gitlite().push(remote, branch);
}

void SomeObj::fetch(const std::string& remote, const std::string& branch) {
    Gitlite().fetch(remote, branch);
}

void SomeObj::pull(const std::string& remote, const std::string& branch) {
    Gitlite().pull(remote, branch);
}

void SomeObj::diff() {
    Gitlite().diff();
}

void SomeObj::diffWithCommit(const std::string& revision) {
    Gitlite().diffWithCommit(revision);
}

void SomeObj::diffBetween(const std::string& revision1,
                          const std::string& revision2) {
    Gitlite().diffBetween(revision1, revision2);
}

void SomeObj::show() {
    Gitlite().show();
}

void SomeObj::show(const std::string& revision) {
    Gitlite().show(revision);
}