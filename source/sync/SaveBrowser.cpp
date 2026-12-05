// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/SaveBrowser.h"

#include "app/DebugLog.h"
#include "sync/GameName.h"

#include <algorithm>

SaveBrowser::SaveBrowser(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                         SaveRegistry &registry, const std::string &rootFolderId,
                         const std::string &savedata, const std::string &ownSave,
                         const std::string &workDirectory, const SaveTarget *target)
    : m_state(state), m_cloud(cloud), m_scanner(storage, savedata, ownSave),
      m_archives(cloud, state, storage, registry, m_noDisplay, savedata, ownSave, workDirectory,
                 target),
      m_rootFolderId(rootFolderId), m_ownSave(ownSave)
{
}

bool SaveBrowser::Refresh()
{
    return ListCloudSaves(m_cloud, m_rootFolderId, m_ownSave, m_state, m_saves);
}

bool SaveBrowser::Has(const std::string &name) const
{
    return m_saves.count(name) != 0;
}

std::vector<CloudGame> SaveBrowser::Games() const
{
    std::vector<CloudGame> games;
    std::string title;
    // The saves are sorted by name, so the saves of a game come one after the other.
    for (const auto &save : m_saves)
    {
        const std::string titleId = TitleId(save.first);
        if (games.empty() || games.back().titleId != titleId)
        {
            title.clear();
            games.push_back(CloudGame{titleId, titleId, titleId, std::vector<std::string>()});
        }
        if (title.empty())
        {
            title = save.second.texts.title.empty() ? m_archives.LocalTexts(save.first).title
                                                    : save.second.texts.title;
            games.back().name = GameName(titleId, title);
            games.back().label = GameLabel(titleId, title);
        }
        games.back().saves.push_back(save.first);
    }
    // RFC 3339 times in one form sort as text does.
    for (CloudGame &game : games)
    {
        std::stable_sort(game.saves.begin(), game.saves.end(),
                         [this](const std::string &a, const std::string &b)
                         { return Save(a).modified > Save(b).modified; });
    }
    std::stable_sort(games.begin(), games.end(),
                     [](const CloudGame &a, const CloudGame &b)
                     {
                         return LessIgnoringCase(a.name, b.name) ||
                                (!LessIgnoringCase(b.name, a.name) && a.titleId < b.titleId);
                     });
    return games;
}

const CloudSave &SaveBrowser::Save(const std::string &name) const
{
    return m_saves.at(name);
}

SaveStatus SaveBrowser::Status(const std::string &name)
{
    const CloudSave &cloud = Save(name);
    const LocalSave local = m_scanner.ScanSave(name);
    if (local.files.empty())
    {
        return SaveStatus::Missing;
    }
    const SaveBase *base = m_state.Find(name);
    const bool baseSaysSame = base != nullptr && !base->downloading &&
                              base->fileId == cloud.fileId && base->md5 == cloud.md5 &&
                              base->fingerprint == local.fingerprint;
    if (baseSaysSame || m_archives.ArchiveMd5(local) == cloud.md5)
    {
        return SaveStatus::Same;
    }
    return SaveStatus::Different;
}

Copied SaveBrowser::Copy(const std::string &name, const CopyPlace &place)
{
    debugPrintf("SaveBrowser::Copy: %s\n", name.c_str());
    return m_archives.Copy(name, Save(name), place);
}

Uploaded SaveBrowser::Upload(const std::string &name)
{
    const LocalSave save = m_scanner.ScanSave(name);
    if (save.files.empty())
    {
        return Uploaded::Failed;
    }
    // The app's own save is never copied to the cloud, as the sync leaves it too.
    if (name == m_ownSave || m_archives.LocalCopyProtected(name))
    {
        return Uploaded::NotAllowed;
    }
    debugPrintf("SaveBrowser::Upload: %s\n", name.c_str());
    bool stored = false;
    m_archives.QueueUpload(
        save, m_rootFolderId, Has(name) ? Save(name).fileId : std::string(), false,
        [this, &save, &stored](const Json &item)
        {
            if (!item.Has("id"))
            {
                return;
            }
            m_state.Record(save.name, SaveBase{item["id"].Str(), item["md5Checksum"].Str(),
                                               save.fingerprint, false});
            stored = true;
        });
    m_archives.UploadQueue({name});
    return stored ? Uploaded::Done : Uploaded::Failed;
}

std::string SaveBrowser::LocalTitle(const std::string &name) const
{
    return m_archives.LocalTexts(name).title;
}

RemoveResult SaveBrowser::Remove(const std::string &name)
{
    if (!m_scanner.ScanSave(name).files.empty())
    {
        return RemoveResult::OnConsole;
    }
    if (Has(name) && !m_cloud.TrashFile(Save(name).fileId))
    {
        return RemoveResult::Failed;
    }
    debugPrintf("SaveBrowser::Remove: %s\n", name.c_str());
    m_state.Forget(name);
    m_saves.erase(name);
    return RemoveResult::Removed;
}
