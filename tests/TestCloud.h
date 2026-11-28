// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/CloudStorage.h"

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

/** One folder or file in the test cloud. */
struct TestCloudItem
{
    std::string title;
    std::string parentId;
    std::string mimeType;
    std::string content;
};

/**
 * A cloud in memory that answers at once and sends its queue one request after the other. It
 * can fail searches and lose the answer to a create, as a real one sometimes does.
 */
class TestCloud : public CloudStorage
{
  public:
    TestCloud();

    /** Makes every search and listing fail from now on, or work again. */
    void FailSearches(bool fail);
    /** Makes every download from now on arrive with a byte too many, or whole again. */
    void DamageDownloads(bool damage);
    /** Every move to the trash after this many more fails, as a request without an answer. */
    void FailTrashesAfter(int trashesBefore);
    /** The create after this many more creates is done, but its answer is lost. */
    void LoseAnswerOfCreate(int createsBefore);
    /** How many folders and files were created. */
    int Creates() const;
    /** How many files were downloaded. */
    int Downloads() const;
    /** How many stored files were overwritten. */
    int Updates() const;
    /** What the cloud shows about a file; empty when nothing was given. */
    std::string Description(const std::string &id) const;
    /** Whether a file carries the mark of a save kept in the cloud only. */
    bool CloudOnly(const std::string &id) const;
    /** Changes what the cloud shows about a file, as the user can on the Drive website. */
    void SetDescription(const std::string &id, const std::string &description);
    /** Sets when the cloud says a file last changed, in the form Drive gives it. */
    void SetModified(const std::string &id, const std::string &modified);
    /** When the cloud says a file last changed; empty when it took the time of the upload. */
    std::string Modified(const std::string &id) const;
    /** Every item, by id. */
    const std::map<std::string, TestCloudItem> &Items() const;
    /**
     * The titles under a folder, one per line, indented by depth and sorted; a folder ends in /.
     * @param parentId the folder
     * @return the listing
     */
    std::string Tree(const std::string &parentId) const;
    /** Stores a file directly, as another program would. */
    std::string Store(const TestCloudItem &item);
    /** Stores a file directly under an id, as an item that was there before would be. */
    void Store(const std::string &id, const TestCloudItem &item);
    /** Deletes an item directly, as the user would on the Drive website. */
    void Delete(const std::string &id);

    bool FindFolder(const std::string &title, const std::string &parentId, Json &folder) override;
    bool ListFiles(const std::string &folderId, Json::Array &files) override;
    Json CreateFolder(const std::string &title, const std::string &parentId) override;
    Json UploadFile(const std::string &path, const FileToStore &file,
                    const std::string &mimeType) override;
    bool DownloadFile(const std::string &fileId, const std::string &localPath) override;
    /**
     * Takes the file away, as the trash hides it from every listing; one gone already is out, as
     * Drive's "not found" leaves it.
     */
    bool TrashFile(const std::string &fileId) override;
    void QueueFile(const std::string &path, const PrepareFile &prepare, const Done &done) override;
    void RunQueue(const Stop &stop) override;
    bool IsFull() const override;
    Failure LastFailure() const override;

  private:
    /** What the cloud answers about an item. */
    Json Describe(const std::string &id) const;
    /** Adds an item; its answer is lost when LoseAnswerOfCreate() says so. */
    Json Create(const TestCloudItem &item, const std::string &description, bool cloudOnly);
    /** Dates a stored file as an upload of it would. */
    void TakeDate(const std::string &id, const FileToStore &file);

    std::map<std::string, TestCloudItem> m_items;
    std::map<std::string, std::string> m_descriptions;
    std::map<std::string, std::string> m_modified;
    std::map<std::string, bool> m_cloudOnly;
    std::vector<std::function<void()>> m_queue;
    bool m_failSearches;
    bool m_damageDownloads;
    int m_trashesUntilFailure;
    int m_createsUntilLostAnswer;
    int m_creates;
    int m_updates;
    int m_downloads;
    int m_nextId;
};
