// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/CloudSaves.h"
#include "sync/CloudStorage.h"
#include "sync/LocalStorage.h"
#include "sync/Resign.h"
#include "sync/SaveRegistry.h"
#include "sync/SaveScanner.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"

#include <functional>
#include <string>
#include <vector>

/** What downloading a save came to. */
enum class Downloaded
{
    Failed,
    Done,
    /** Downloaded as it was, as it could not be made the target's; the game may refuse it. */
    DoneNotResigned
};

/** Where a copy of saves from the cloud goes, and whose they become there. */
struct CopyPlace
{
    /**
     * The directory the save folders go in. The user's own savedata makes a copy a download, as
     * the sync's, with its base.
     */
    std::string savedata;
    /**
     * Whom a copied save is made to belong to. A USB device takes none: it keeps saves as they
     * are. A user's place without one, as when that user's ids cannot be read, refuses every
     * save. The user's own savedata takes the SaveArchives' target instead, alike.
     */
    const SaveTarget *target;
    /**
     * Where each save folder copied whole is registered. The user's own savedata takes the
     * SaveArchives' registry instead.
     */
    SaveRegistry *registry;
    /** Whether it is a USB device, whose lack of room is told apart from other failures. */
    bool removable;
};

/** What copying a save came to. */
enum class Copied
{
    Done,
    /** The place has a save folder of the name already, which a copy never replaces. */
    Exists,
    /**
     * The save's game forbids copying it to another user or a USB device, or it cannot be made
     * the user's it goes to.
     */
    NotAllowed,
    /** The USB device has too little room for the save. */
    NoRoom,
    Failed
};

/**
 * A user's saves as archives: writing a save's archive, and downloading an archive from the
 * cloud into its save folder, made the user's own on the way. For the app thread only.
 */
class SaveArchives
{
  public:
    /**
     * @param cloud where the archives are kept
     * @param state the base of every save
     * @param storage the console's hard disk
     * @param registry where each save folder a download wrote whole is registered
     * @param display what the user sees of a download
     * @param savedata the user's savedata directory
     * @param ownSave a save folder of the app itself, which is never backed up
     * @param workDirectory where archives are kept while they move
     * @param target whom a save downloaded is made to belong to; null to leave downloads as they
     *        are, and to refuse copies to the user
     */
    SaveArchives(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                 SaveRegistry &registry, SyncDisplay &display, const std::string &savedata,
                 const std::string &ownSave, const std::string &workDirectory,
                 const SaveTarget *target);
    SaveArchives(const SaveArchives &) = delete;
    SaveArchives &operator=(const SaveArchives &) = delete;

    /** Where a save's archive is kept while it moves. */
    std::string ArchivePath(const std::string &name) const;
    /**
     * Writes a save's archive.
     * @param save the save
     * @param path where the archive goes
     * @return the archive's MD5; empty when a file of the save cannot be read or archived, or
     * the archive cannot be written
     */
    std::string WriteArchive(const LocalSave &save, const std::string &path);
    /**
     * The MD5 a save's archive has now; the archive is written to tell and removed at once.
     * @return the MD5; empty when the archive cannot be written
     */
    std::string ArchiveMd5(const LocalSave &save);
    /**
     * Downloads a save from the cloud. The archive's MD5 and every header are checked before
     * any file of the save is replaced, and the base says a download is under way until every file
     * is written, so a disk failure halfway is known to the next run. A save of another user or
     * console is made the target's; one that cannot be is still downloaded, as it is. A save
     * downloaded whole has its folder registered, so that the system lists it.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @return what came of it
     */
    Downloaded Download(const std::string &name, const CloudSave &cloudSave);
    /**
     * Copies a save from the cloud into a place, as the Saved Data Utility copies one: never over
     * a save folder of the same name, and one whose game forbids copying never to another user or
     * a USB device. A save copied to a user is made that user's, and refused when it cannot be,
     * rather than left one the game may refuse. A copy into the user's own savedata is written as
     * Download() writes one, with its base; one elsewhere keeps no base. What a failed copy wrote
     * is removed again, with the base it was given, so that the next copy is not refused for it.
     * A save copied whole has its folder registered.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @param place where it goes
     * @return what came of it
     */
    Copied Copy(const std::string &name, const CloudSave &cloudSave, const CopyPlace &place);
    /** The texts of a save's PARAM.SFO on the console; empty when it cannot be read. */
    SaveTexts LocalTexts(const std::string &name) const;
    /** Whether a save's PARAM.SFO on the console forbids copying it (ReadSfoCopyProtected()). */
    bool LocalCopyProtected(const std::string &name) const;
    /**
     * Queues a save's archive for upload; the archive is written when its turn comes and removed
     * once it is uploaded.
     * @param save the save; it must outlive the queue's run
     * @param folderId the cloud folder of the archives
     * @param fileId the archive to replace in the cloud; empty to create one
     * @param cloudOnly whether to mark it as kept in the cloud only
     * @param stored takes what the cloud says about the stored archive; without "id" when it
     * failed
     */
    void QueueUpload(const LocalSave &save, const std::string &folderId, const std::string &fileId,
                     bool cloudOnly, const std::function<void(const Json &)> &stored);
    /**
     * Uploads the cloud's whole queue, until all is uploaded, the user stops or the cloud is full;
     * the archives a stopped queue leaves behind are removed.
     * @param names the saves whose archives were queued, by this or by another SaveArchives with
     * the same work directory
     */
    void UploadQueue(const std::vector<std::string> &names);
    /** True when the user stopped or the cloud has no room left. */
    bool Stopped() const;

  private:
    /** Where a file's content lies in an archive. */
    struct ArchivedFile
    {
        std::string name;
        unsigned long long offset;
        unsigned long long size;
    };

    /** A save's archive downloaded whole, ready to be written into a save folder. */
    struct FetchedArchive
    {
        std::string path;
        std::vector<ArchivedFile> files;
        /** Only these are held in memory: a resign changes them, and they are small. */
        std::vector<TarFile> signing;
    };

    /** Reads a save's PARAM.SFO on the console; false when it cannot be read. */
    bool ReadLocalSfo(const std::string &name, std::string &sfo) const;
    /**
     * Downloads a save's archive and reads its headers, checking its MD5 first.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @param fetched receives the archive; nothing is left of it when it fails
     * @return false when it could not be downloaded whole
     */
    bool Fetch(const std::string &name, const CloudSave &cloudSave, FetchedArchive &fetched);
    /**
     * Writes a fetched archive into the user's own save folder, with its base, as Download()
     * describes; the archive is removed.
     * @return false when a file cannot be written
     */
    bool WriteOwn(const std::string &name, const CloudSave &cloudSave, FetchedArchive &fetched);
    /**
     * Removes what a copy that failed wrote: half a save is no save, and its folder would refuse
     * the next copy.
     * @param folder the copy's new save folder
     * @param files the archive's files, which it may have written
     */
    void RemoveHalfCopy(const std::string &folder, const std::vector<ArchivedFile> &files);
    /**
     * Whether a place takes a fetched save, as Copy() describes, which is then made the place's
     * user's; a user's place has TargetOf() already.
     * @param own whether the place is the user's own savedata
     * @return Done when it takes it; else why it does not
     */
    Copied TakeCopy(const std::string &name, FetchedArchive &fetched, const CopyPlace &place,
                    bool own) const;
    /**
     * Whom a save copied to a place is made to belong to.
     * @param own whether the place is the user's own savedata, which takes the archives' target
     * @return null when the user's ids cannot be read, or for a USB device
     */
    const SaveTarget *TargetOf(const CopyPlace &place, bool own) const;
    /**
     * Writes a fetched archive that TakeCopy() took into a new save folder of another place, as
     * Copy() describes; the archive is removed.
     */
    Copied WriteElsewhere(const std::string &name, FetchedArchive &fetched, const CopyPlace &place);
    /**
     * Whether a USB device has room for what a save's files still need in their folder: all of
     * them before the copy, the rest after a write failed. A disk that cannot tell has room.
     */
    bool HasRoom(const CopyPlace &place, const std::string &folder,
                 const std::vector<ArchivedFile> &files) const;

    /**
     * Copies part of a file to the end of another, a piece at a time.
     * @param to the file to add to; Write() created it
     * @param from the file to copy from
     * @param offset where the part starts in from
     * @param size the part's bytes
     * @return false when from cannot be read whole, or to cannot be written
     */
    bool CopyPart(const std::string &to, const std::string &from, unsigned long long offset,
                  unsigned long long size);
    /**
     * Reads an archive's headers, and the content of the files a resign changes.
     * @param path the archive
     * @param files receives where each file lies in it
     * @param signing receives PARAM.SFO and PARAM.PFD, which are small
     * @return false when it is not a save's archive, is cut short, or holds a PARAM.SFO or
     * PARAM.PFD too large to be one
     */
    bool ListArchive(const std::string &path, std::vector<ArchivedFile> &files,
                     std::vector<TarFile> &signing) const;
    /**
     * Writes a save's files from its archive into the save folder.
     * @param folder the save folder
     * @param path the archive
     * @param files where each file lies in the archive
     * @param signing the files a resign changed, written as they are now
     * @return false when a file cannot be written
     */
    bool WriteSaveFiles(const std::string &folder, const std::string &path,
                        const std::vector<ArchivedFile> &files,
                        const std::vector<TarFile> &signing);

    CloudStorage &m_cloud;
    SyncState &m_state;
    LocalStorage &m_storage;
    SaveRegistry &m_registry;
    SyncDisplay &m_display;
    const SaveScanner m_scanner;
    const std::string m_savedata;
    const std::string m_workDirectory;
    const SaveTarget *m_target;
};
