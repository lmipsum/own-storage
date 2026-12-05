// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/CloudSaves.h"
#include "sync/CloudStorage.h"
#include "sync/LocalStorage.h"
#include "sync/SaveArchives.h"
#include "sync/SaveRegistry.h"
#include "sync/SaveScanner.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"

#include <map>
#include <string>
#include <vector>

/** A game that has saves in the cloud. */
struct CloudGame
{
    std::string titleId;
    /** The game's title as the user sees it; its ID when the title is not known. */
    std::string name;
    /** How the user sees the game named, with its ID. */
    std::string label;
    /** Its saves in the cloud, the one stored last first. */
    std::vector<std::string> saves;
};

/** How a save in the cloud is on the console. */
enum class SaveStatus
{
    /** The console does not have it. */
    Missing,
    /** The console has the cloud's copy. */
    Same,
    /** The console has it with other content. */
    Different
};

/** What deleting a save from the cloud came to. */
enum class RemoveResult
{
    /** Moved to the cloud's trash, or gone from the cloud already. */
    Removed,
    /** The console has it, so the next sync would only upload it again. */
    OnConsole,
    Failed
};

/** What copying one of the user's saves to the cloud came to. */
enum class Uploaded
{
    Done,
    /** The save's game forbids copying it, or it is the app's own. */
    NotAllowed,
    /** The console has no such save, its archive could not be written, or the cloud refused it. */
    Failed
};

/**
 * The user's saves in the cloud, game by game, for copying or deleting them one at a time, and the
 * user's own saves for copying them there. A save copied either way gets its base, as one the sync
 * moved would. For the app thread only.
 */
class SaveBrowser
{
  public:
    /**
     * @param cloud where the backup is kept
     * @param state the base of every save
     * @param storage the console's hard disk
     * @param registry where each save folder copied whole to the user is registered
     * @param rootFolderId the cloud id of the Own Storage folder
     * @param savedata the user's savedata directory
     * @param ownSave a save folder of the app itself, which is never backed up
     * @param workDirectory where archives are kept while they move
     * @param target whom a save copied to the user is made to belong to; null when the user's ids
     *        cannot be read, which refuses such a copy
     */
    SaveBrowser(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                SaveRegistry &registry, const std::string &rootFolderId,
                const std::string &savedata, const std::string &ownSave,
                const std::string &workDirectory, const SaveTarget *target);
    SaveBrowser(const SaveBrowser &) = delete;
    SaveBrowser &operator=(const SaveBrowser &) = delete;

    /** Lists the saves in the cloud anew; false when they cannot be listed. */
    bool Refresh();
    /** Whether the cloud has a save of the name, as last listed. */
    bool Has(const std::string &name) const;
    /** The games with saves in the cloud, sorted by name from A to Z. */
    std::vector<CloudGame> Games() const;
    /**
     * A save's archive in the cloud.
     * @param name a save from Games()
     */
    const CloudSave &Save(const std::string &name) const;
    /**
     * How a save from Games() is on the console. Its archive is written to tell, unless the base
     * already says the console has the cloud's copy.
     */
    SaveStatus Status(const std::string &name);
    /**
     * Moves a save to the cloud's trash, only when the console does not have it; its base goes with
     * it. A save the cloud no longer has, as the XMB may still list one, is removed already. The
     * user has confirmed it on the XMB already, so it asks nothing.
     */
    RemoveResult Remove(const std::string &name);
    /** Copies a save from Games() into a place, as SaveArchives::Copy() does; it asks nothing. */
    Copied Copy(const std::string &name, const CopyPlace &place);
    /**
     * Copies one of the user's saves to the cloud, as the sync uploads one: it replaces the cloud's
     * archive of the name, and gets its base, so that the next sync finds the two the same. Not
     * one whose game forbids copying it, nor the app's own. It asks nothing; Has() and Save() still
     * tell the listing of before until Refresh().
     */
    Uploaded Upload(const std::string &name);
    /** The title of the user's save's game, as its PARAM.SFO has it; empty when not known. */
    std::string LocalTitle(const std::string &name) const;

  private:
    SyncState &m_state;
    CloudStorage &m_cloud;
    const SaveScanner m_scanner;
    /** The archives' progress, which nothing shows: a copy shows its own bar for each save. */
    NoSyncDisplay m_noDisplay;
    SaveArchives m_archives;
    const std::string m_rootFolderId;
    const std::string m_ownSave;
    std::map<std::string, CloudSave> m_saves;
};
