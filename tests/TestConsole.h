// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <ctime>
#include <string>

/**
 * A console's disks in a fresh temporary directory: every /dev_ path, of the hard disk or a USB
 * drive, lands under it; other paths stay as they are.
 */
class TestConsole : public LocalStorage
{
  public:
    TestConsole();
    ~TestConsole() override;
    TestConsole(const TestConsole &) = delete;
    TestConsole &operator=(const TestConsole &) = delete;

    /** Where a console path is on the PC. */
    std::string Map(const std::string &path) const;
    /** Puts a file there, with its directories, and sets when it was last changed. */
    void Put(const std::string &path, const std::string &content, std::time_t changed);
    /** A file's content; empty when it cannot be read. */
    std::string Content(const std::string &path) const;
    /** Makes a directory with every missing one on the way. */
    void MakeDirectories(const std::string &path);
    /** Sets the room the disks have left, which FreeBytes() then tells of every directory. */
    void SetFreeBytes(unsigned long long bytes);
    /**
     * Makes every write under a directory fail after a number of them, as a disk that fails
     * halfway; an empty directory makes writes work again.
     */
    void FailWritesIn(const std::string &directory, int writesBefore);
    /** Whether a file or directory is there. */
    bool Exists(const std::string &path) const;
    /** A directory on the PC for files outside the console, such as the sync state. */
    const std::string &Scratch() const;
    /** Whether a directory has been listed, which tells what was read of a drive. */
    bool WasListed(const std::string &directory) const;

    std::vector<std::string> List(const std::string &directory) const override;
    bool Status(const std::string &path, FileStatus &status) const override;
    std::string Md5(const std::string &path) const override;
    bool Read(const std::string &path, std::string &content) const override;
    bool ReadPart(const std::string &path, unsigned long long offset, std::size_t size,
                  std::string &content) const override;
    bool Write(const std::string &path, const std::string &content) override;
    bool Append(const std::string &path, const std::string &content) override;
    void Remove(const std::string &path) override;
    void MakeDirectory(const std::string &path) override;
    void RemoveDirectory(const std::string &path) override;
    /** False until SetFreeBytes() is called, as for a disk that cannot tell. */
    bool FreeBytes(const std::string &directory, unsigned long long &bytes) const override;

  private:
    std::string m_root;
    std::string m_scratch;
    mutable std::vector<std::string> m_listed;
    bool m_freeKnown = false;
    unsigned long long m_freeBytes = 0;
    std::string m_failingDirectory;
    int m_writesBeforeFailure = 0;

    /** Whether a write to a path is one FailWritesIn() makes fail, counting it. */
    bool WriteFails(const std::string &path);
};
