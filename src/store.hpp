// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "state.hpp"
#include <QString>
#include <vector>
namespace mizer {
class Store {
public:
    explicit Store(QString root);
    QString root() const { return root_; }
    QString directory(const Model &m) const;
    QString imagePath(const Model &m, const std::string &image) const;
    std::vector<Model> loadAll() const;
    bool save(const Model &m) const;
    bool equivalent(const Model &a,const Model &b) const;
    std::string defaultAudio() const;
    bool saveDefaultAudio(const std::string &uuid) const;
    bool onEntry()const;
    bool saveOnEntry(bool)const;
    int variationMs() const;
    bool saveVariationMs(int ms) const;
    bool saveActive(const std::string &id) const;
    std::string active() const;
    QString language() const;
    bool dockBlockVisible(const QString &key) const;
    bool saveDockBlock(const QString &key,bool visible) const;
    bool saveLanguage(const QString &language) const;
    Model create(const QString &name) const;
    bool duplicate(const Model &from, Model &to, const QString &name) const;
    bool remove(const Model &m) const;
    bool exportModel(const Model &m,const QString &path)const;
    bool importModel(const QString &path,Model &out)const;
    Animation importGif(const Model &m,const QString &path) const;
    std::string importPng(const Model &m, const QString &path) const;
private:
    QString root_;
};
}
