// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "auth/AuthorizedQueue.h"
#include "net/HttpClient.h"
#include "sync/CloudStorage.h"
#include "json/Json.h"

#include <functional>
#include <string>
#include <vector>

class GoogleDeviceAuth;

/** What the app shows while GoogleDrive moves a file by itself. */
struct TransferDisplay
{
    /** A file starts to move; the argument is the local file. */
    std::function<void(const std::string &)> begin;
    /** curl's callback with the bytes moved so far. */
    HttpClient::Progress progress;
    /** A file moved in one go, without reports on the way. */
    std::function<void()> end;
};

/** The signed-in Google account, as Drive's about tells it. */
struct DriveAccount
{
    /** How full the storage is: Drive, Gmail and Photos together, as Google counts them. */
    unsigned long long used;
    /** The storage's size; 0 when it has no limit. */
    unsigned long long total;
    /** The account's name; empty when Drive does not tell it. */
    std::string displayName;
    /** The account's address, which no log or file may hold whole; empty when not told. */
    std::string emailAddress;
};

/**
 * Google Drive v2 for the signed-in user. Queued requests go out many at once on an
 * AuthorizedQueue; a queued file too big for one request is uploaded the resumable way once the
 * queue is through. Remembers when Drive refused an upload for lack of room.
 */
class GoogleDrive : public CloudStorage
{
  public:
    /**
     * @param http the connection for requests sent one by one
     * @param auth the sign-in whose token every request carries
     * @param parallel how many queued requests are sent at once at most
     * @param display what the app shows while a file moves by itself
     */
    GoogleDrive(HttpClient &http, GoogleDeviceAuth &auth, unsigned int parallel,
                const TransferDisplay &display);

    bool FindFolder(const std::string &title, const std::string &parentId, Json &folder) override;
    bool ListFiles(const std::string &folderId, Json::Array &files) override;
    Json CreateFolder(const std::string &title, const std::string &parentId) override;
    /**
     * Uploads up to 5 MB in one request, a bigger file (or one that holds the multipart boundary)
     * in a resumable session.
     */
    Json UploadFile(const std::string &path, const FileToStore &file,
                    const std::string &mimeType) override;
    bool DownloadFile(const std::string &fileId, const std::string &localPath) override;
    bool TrashFile(const std::string &fileId) override;

    /**
     * Uploads the file as octetMime. A file that cannot go in one request waits until the queue is
     * through and then is uploaded the resumable way.
     */
    void QueueFile(const std::string &path, const PrepareFile &prepare, const Done &done) override;
    /** Forgets that Drive was full, then sends. */
    void RunQueue(const Stop &stop) override;

    bool IsFull() const override;
    Failure LastFailure() const override;

    /**
     * How full the Google storage is, and whose it is.
     * @param account receives it
     * @return false when Drive cannot be asked
     */
    bool Account(DriveAccount &account);

  private:
    GoogleDrive(const GoogleDrive &) = delete;
    GoogleDrive &operator=(const GoogleDrive &) = delete;

    /**
     * Builds the request that creates a folder.
     * @param title the folder's name
     * @param parentId the folder to create it in
     * @return the request, without the bearer token
     */
    QueuedRequest BuildFolderRequest(const std::string &title, const std::string &parentId);
    /**
     * Builds the request that creates or updates a file with its metadata and content in one
     * go, for the queue.
     * @param file where and how to store it; without fileId to create a new one
     * @param mimeType the content's type
     * @param content the whole file
     * @return the request, without the bearer token
     */
    QueuedRequest BuildMultipartRequest(const FileToStore &file, const std::string &mimeType,
                                        const std::string &content);
    /**
     * Builds the request that gives a created file its modifiedDate.
     * @param file how the file was stored
     * @param mimeType the file's type
     * @param fileId the created file
     * @return the request, without the bearer token
     */
    QueuedRequest BuildDateRequest(const FileToStore &file, const std::string &mimeType,
                                   const std::string &fileId);
    /**
     * Queues the request that gives a created file its modifiedDate.
     * @param file how the file was stored
     * @param fileId the created file
     */
    void QueueDate(const FileToStore &file, const std::string &fileId);
    /**
     * Logs a failed request, and remembers its status and whether Drive refused it for lack of
     * room.
     * @param what what failed, as the debug log names it
     * @param status the HTTP status, or below zero when no answer came
     * @param reply the body Drive answered with
     */
    void NoteFailure(const char *what, long status, const std::string &reply);
    /**
     * Hands Drive's answer to a queued request on, or notes why it failed.
     * @param what what failed, as the debug log names it
     * @param status the HTTP status, or below zero when no answer came
     * @param reply the body Drive answered with
     * @param done takes the item; without "id" when the request failed
     * @return the item done took
     */
    Json FinishQueued(const char *what, long status, const std::string &reply, const Done &done);

    /**
     * The first item a search finds.
     * @param query the search, in the Drive v2 query language
     * @param item receives the item; without "id" when nothing matches
     * @return false when the search failed, so whether the item exists is not known
     */
    bool FindFirst(const std::string &query, Json &item);

    /** Uploads a file that fits in one request together with its metadata. */
    Json UploadInOneRequest(const std::string &path, const FileToStore &file,
                            const std::string &mimeType, const std::string &content);
    /** Uploads a file in a resumable session: the metadata first, then the content. */
    Json UploadResumable(const std::string &path, const FileToStore &file,
                         const std::string &mimeType, long long size);

    HttpClient &m_http;
    GoogleDeviceAuth &m_auth;
    TransferDisplay m_display;
    AuthorizedQueue m_queue;
    /** A queued file that cannot go in one request. */
    struct ResumableFile
    {
        std::string path;
        FileToStore file;
        Done done;
    };

    // The queued files that cannot go in one request, uploaded once the queue is through.
    std::vector<ResumableFile> m_resumable;
    bool m_full;
    long m_lastFailureStatus;
};
