// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SaveFiles.h"
#include "TestCloud.h"
#include "TestConsole.h"

#include "app/CancelHintRequest.h"
#include "app/CloudSaveText.h"
#include "app/LauncherSetup.h"
#include "app/Notice.h"
#include "app/SaveRegisterRequest.h"
#include "app/XmbLists.h"
#include "app/XmbPick.h"
#include "drive/TrashAnswer.h"
#include "net/HttpStatus.h"
#include "sync/Clock.h"
#include "sync/CloudSaves.h"
#include "sync/GameName.h"
#include "sync/ParamPfd.h"
#include "sync/ParamSfo.h"
#include "sync/SaveBrowser.h"
#include "sync/SaveImport.h"
#include "sync/SaveProgress.h"
#include "sync/SaveRegistry.h"
#include "sync/SaveScanner.h"
#include "sync/Sync.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"
#include "sync/Tar.h"

#include <mbedtls/md.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>

namespace
{
/** A display that keeps what the bars said, never asks to stop and answers from a script. */
class ScriptedDisplay : public SyncDisplay
{
  public:
    void SetText(ProgressBar bar, const std::string &text) override
    {
        (bar == ProgressBar::Overall ? overallTexts : currentTexts).push_back(text);
    }
    void Reset(ProgressBar) override {}
    void Advance(ProgressBar, unsigned int) override {}
    bool Cancelled() const override
    {
        return false;
    }
    Answer Ask(const std::string &question) override
    {
        questions.push_back(question);
        if (answers.empty())
        {
            return Answer::None;
        }
        const Answer answer = answers.front();
        answers.erase(answers.begin());
        return answer;
    }

    /** Given in turn; once they run out no answer comes, as when the app closes. */
    std::vector<Answer> answers;
    /** A question asked; empty when there were fewer, so a check fails instead of crashing. */
    std::string Question(std::size_t index) const
    {
        return index < questions.size() ? questions[index] : std::string();
    }

    /** Every question asked. */
    std::vector<std::string> questions;
    /** Every text of each bar, in turn. */
    std::vector<std::string> overallTexts;
    std::vector<std::string> currentTexts;
};

/** A clock the test moves by hand. */
class HandClock : public Clock
{
  public:
    std::time_t Seconds() const override
    {
        return now;
    }

    std::time_t now = 0;
};

/** A registry that keeps the folders it was asked to register, in turn. */
class RecordingRegistry : public SaveRegistry
{
  public:
    void Register(const std::string &folder) override
    {
        folders.push_back(folder);
    }

    std::vector<std::string> folders;
};

/** Whether a bar said the text at some time. */
bool Shown(const std::vector<std::string> &texts, const std::string &text)
{
    return std::find(texts.begin(), texts.end(), text) != texts.end();
}

// Saves written before the first sync.
const std::time_t kWritten = std::time(nullptr) - 3600;
// A later change on the console.
const std::time_t kChanged = kWritten + 60;

// The app's own save in the logged-in user's savedata.
const char kOwnSave[] = "OWNS00001-PROFILE";
const char kSavedata[] = "/dev_hdd0/home/00000001/savedata";
const char kSave[] = "/dev_hdd0/home/00000001/savedata/BLES00001-SAVE";

/** A time as Drive gives modifiedDate. */
std::string CloudTime(std::time_t time)
{
    char text[32];
    std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%S.000Z", std::gmtime(&time));
    return text;
}

/**
 * Fills a console with the logged-in user's saves and the app's own save, another user's save
 * of the same name, and a memory card.
 */
void PutSaves(TestConsole &console)
{
    console.Put(std::string(kSave) + "/PARAM.SFO", MakeSfo("Game One"), kWritten);
    console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kWritten);
    console.Put("/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/DATA.BIN", "data-2", kWritten);
    console.Put("/dev_hdd0/home/00000001/savedata/OWNS00001-PROFILE/MARKER.DAT", "1", kWritten);
    console.Put("/dev_hdd0/home/00000002/savedata/BLES00001-SAVE/DATA.BIN", "other user", kWritten);
    console.Put("/dev_hdd0/savedata/vmc/CARD1.VM2", "card", kWritten);
}

/** A user of a console whose ids could be read, whom saves are made to belong to. */
const SaveTarget kHere{TestOwner(2, 'b', ""), std::string(kIdpsSize, '\x22')};

/** What the first sync of PutSaves() leaves in the Own Storage folder. */
const char kFirstSyncTree[] = "BLES00001-SAVE.tar\n"
                              "BLUS00002-AUTO.tar\n";

/** A cloud and the logged-in user's console, as runs of the app see them. */
struct Setup
{
    TestConsole console;
    TestCloud cloud;
    RecordingRegistry registry;
    ScriptedDisplay display;
    HandClock clock;
    std::string rootId;
    /** Whom saves downloaded are made to belong to; null to leave them as they are. */
    const SaveTarget *target = nullptr;

    Setup()
    {
        rootId = cloud.CreateFolder(driveFolderName, "root")["id"].Str();
    }

    /** One run of the app on a console, with the state that console kept. */
    bool Run(TestConsole &on, const std::string &savedata)
    {
        SyncState state(on.Scratch() + "/state.json", on.Scratch() + "/state.backup");
        state.Load();
        return Sync(cloud, state, on, registry, display, clock, rootId, savedata, kOwnSave,
                    on.Scratch(), target)
            .Run();
    }

    /** One run of the app on the logged-in user's console. */
    bool Run()
    {
        return Run(console, kSavedata);
    }

    /** The cloud id of a save's archive; empty when there is none. */
    std::string ArchiveId(const std::string &save) const
    {
        for (const auto &item : cloud.Items())
        {
            if (item.second.title == save + ".tar")
            {
                return item.first;
            }
        }
        return std::string();
    }

    /**
     * Plays the save on another console of the same user, then on this one, so that it changed
     * on both sides since its base.
     */
    void ChangeOnBothSides()
    {
        TestConsole other;
        other.MakeDirectories(kSavedata);
        Run(other, kSavedata);
        other.Put(std::string(kSave) + "/DATA.BIN", "played there", kChanged);
        Run(other, kSavedata);
        console.Put(std::string(kSave) + "/DATA.BIN", "played here", kChanged);
    }

    /** Deletes a save on this console. */
    void DeleteSave(const std::string &save)
    {
        const std::string folder = std::string(kSavedata) + "/" + save;
        for (const std::string &file : console.List(folder))
        {
            console.Remove(folder + "/" + file);
        }
        console.RemoveDirectory(folder);
    }

    /** The files in the cloud's archive of a save. */
    std::vector<TarFile> Archive(const std::string &save) const
    {
        std::vector<TarFile> files;
        for (const auto &item : cloud.Items())
        {
            if (item.second.title == save + ".tar")
            {
                ReadTar(item.second.content, files);
            }
        }
        return files;
    }
};
/** The cloud's saves as one console of the user sees them, to download or delete one by one. */
struct Browsing
{
    Browsing(Setup &setup, TestConsole &on)
        : state(on.Scratch() + "/state.json", on.Scratch() + "/state.backup"),
          browser(setup.cloud, state, on, setup.registry, setup.rootId, kSavedata, kOwnSave,
                  on.Scratch(), setup.target)
    {
        state.Load();
        browser.Refresh();
    }

    SyncState state;
    SaveBrowser browser;
};
} // namespace

TEST(ArchiveKeepsTheBytesOfTheArchivesUploadedBefore)
{
    Setup setup;
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/B.BIN", "bb", kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/A.BIN", "a", kWritten);
    setup.Run();
    // The MD5 an archive of these files had before archives were written a file at a time.
    const std::string archive = setup.cloud.Items().at(setup.ArchiveId("BLES00009-GOLD")).content;
    unsigned char digest[16];
    mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_MD5),
               reinterpret_cast<const unsigned char *>(archive.data()), archive.size(), digest);
    std::string md5;
    for (const unsigned char byte : digest)
    {
        char hex[3];
        std::snprintf(hex, sizeof hex, "%02x", byte);
        md5 += hex;
    }
    CHECK_EQUAL(std::string("7ac9469dbf90f4831dc4e29f4bb1cc57"), md5);
}

TEST(LargeSaveIsUploadedAndDownloadedAPieceAtATime)
{
    Setup setup;
    PutSaves(setup.console);
    // Larger than the pieces a large file moves in, and not a whole number of them.
    std::string big(2 * 1024 * 1024 + 700, '\0');
    for (std::size_t i = 0; i < big.size(); ++i)
    {
        big[i] = static_cast<char>(i % 251);
    }
    setup.console.Put(std::string(kSave) + "/BIG.DAT", big, kWritten);
    setup.Run();
    // The archive is the one a save always gave, so its MD5 matches the archives uploaded before.
    std::string data;
    std::string sfo;
    setup.console.Read(std::string(kSave) + "/DATA.BIN", data);
    setup.console.Read(std::string(kSave) + "/PARAM.SFO", sfo);
    CHECK(setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE")).content ==
          MakeTar({{"BIG.DAT", big}, {"DATA.BIN", data}, {"PARAM.SFO", sfo}}));
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    std::string downloaded;
    CHECK(other.Read(std::string(kSave) + "/BIG.DAT", downloaded));
    CHECK(downloaded == big);
}

TEST(ArchiveIsTheSameWhateverTheOrderAndReadsBack)
{
    const std::vector<TarFile> files = {{"PARAM.SFO", "sfo"}, {"DATA.BIN", std::string(700, 'x')}};
    const std::string archive = MakeTar(files);
    CHECK_EQUAL(archive, MakeTar({files[1], files[0]}));
    std::vector<TarFile> read;
    CHECK(ReadTar(archive, read));
    CHECK_EQUAL(std::size_t(2), read.size());
    CHECK_EQUAL(std::string("DATA.BIN"), read[0].name);
    CHECK_EQUAL(std::string(700, 'x'), read[0].content);
    CHECK_EQUAL(std::string("sfo"), read[1].content);
}

TEST(ArchiveThatLeavesTheSaveOrIsCutShortIsRefused)
{
    std::vector<TarFile> read;
    CHECK(!ReadTar(MakeTar({{"..", "x"}}), read));
    CHECK(!ReadTar(MakeTar({{"DIR/FILE", "x"}}), read));
    const std::string archive = MakeTar({{"DATA.BIN", "data"}});
    CHECK(!ReadTar(archive.substr(0, archive.size() - 1024), read));
    std::string damaged = archive;
    damaged[0] = 'X';
    CHECK(!ReadTar(damaged, read));
}

TEST(FirstSyncUploadsOneArchivePerSaveOfTheUserAlone)
{
    Setup setup;
    PutSaves(setup.console);
    CHECK(setup.Run());
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    const std::vector<TarFile> files = setup.Archive("BLES00001-SAVE");
    CHECK_EQUAL(std::size_t(2), files.size());
    CHECK_EQUAL(std::string("data-1"), files[0].content);
}

TEST(SyncShowsTheGameOfEachSaveItMoves)
{
    Setup setup;
    PutSaves(setup.console);
    CHECK(setup.Run(setup.console, kSavedata));
    // A save without its PARAM.SFO's title is named by its game's ID.
    CHECK(Shown(setup.display.currentTexts, "Uploading Game One"));
    CHECK(Shown(setup.display.currentTexts, "Uploading BLUS00002"));
    CHECK(Shown(setup.display.overallTexts, "Saves: 2 of 2"));
    TestConsole other;
    CHECK(setup.Run(other, kSavedata));
    CHECK(Shown(setup.display.currentTexts, "Downloading Game One"));
}

TEST(TimeLeftIsToldBySizeOnceTheSavesDoneTellEnough)
{
    const unsigned long long megabyte = 1024 * 1024;
    ScriptedDisplay display;
    HandClock clock;
    // Each save weighs its size and a megabyte more: 4 saves of 11 MB weigh 15 MB together.
    SaveProgress progress(display, clock, 4, 11 * megabyte);
    clock.now = 5;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 1 of 4"), display.overallTexts.back());
    // 4 MB took 24 s, so the 11 MB left take 66 s.
    clock.now = 24;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 2 of 4, about 1 min left"), display.overallTexts.back());
    // 6 MB took 60 s, so the last save's 9 MB take 90 s; nothing is left after it.
    clock.now = 60;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 3 of 4, about 2 min left"), display.overallTexts.back());
    clock.now = 150;
    progress.Advance(8 * megabyte);
    CHECK_EQUAL(std::string("Saves: 4 of 4"), display.overallTexts.back());
    CHECK_EQUAL(std::string("less than a minute left"), SaveProgress::TimeLeft(59));
    CHECK_EQUAL(std::string("about 1 min left"), SaveProgress::TimeLeft(89));
    CHECK_EQUAL(std::string("about 2 min left"), SaveProgress::TimeLeft(90));
}

TEST(UnchangedRerunUploadsNothing)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int creates = setup.cloud.Creates();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(ChangedSaveReplacesItsArchive)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int creates = setup.cloud.Creates();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1 changed", kChanged);
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(1, setup.cloud.Updates());
    CHECK_EQUAL(std::string("data-1 changed"), setup.Archive("BLES00001-SAVE")[0].content);
}

TEST(UploadedSaveIsDatedByItsNewestFile)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kChanged);
    setup.Run();
    CHECK_EQUAL(CloudTime(kChanged), setup.cloud.Modified(setup.ArchiveId("BLES00001-SAVE")));
    // Now the file that sorts last is the newest.
    setup.console.Put(std::string(kSave) + "/PARAM.SFO", MakeSfo("Game One v2"), kChanged + 60);
    setup.Run();
    CHECK_EQUAL(CloudTime(kChanged + 60), setup.cloud.Modified(setup.ArchiveId("BLES00001-SAVE")));
}

TEST(TouchedButSameSaveUploadsNothing)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kChanged);
    setup.Run();
    setup.Run();
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(CreateWithLostAnswerIsTakenOverNextRun)
{
    Setup setup;
    PutSaves(setup.console);
    setup.cloud.LoseAnswerOfCreate(0);
    setup.Run();
    const int creates = setup.cloud.Creates();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(0, setup.cloud.Updates());
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
}

TEST(NewConsoleGetsTheBackupUnderAnotherUserNumber)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    // The same person is user 2 there; the console made that user's savedata directory.
    other.Put("/dev_hdd0/home/00000002/localusername", "two", kWritten);
    other.MakeDirectory("/dev_hdd0/home/00000002/savedata");
    CHECK(setup.Run(other, "/dev_hdd0/home/00000002/savedata"));
    CHECK_EQUAL(std::string("data-1"),
                other.Content("/dev_hdd0/home/00000002/savedata/BLES00001-SAVE/DATA.BIN"));
    CHECK_EQUAL(std::string("data-2"),
                other.Content("/dev_hdd0/home/00000002/savedata/BLUS00002-AUTO/DATA.BIN"));
}

TEST(SaveChangedOnAnotherConsoleIsDownloaded)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories("/dev_hdd0/home/00000001/savedata");
    setup.Run(other, kSavedata);
    other.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    other.Remove(std::string(kSave) + "/PARAM.SFO");
    setup.Run(other, kSavedata);
    setup.Run();
    CHECK_EQUAL(std::string("played on"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!setup.console.Exists(std::string(kSave) + "/PARAM.SFO"));
    // What was downloaded is the base now: the next run has nothing to do.
    const int updates = setup.cloud.Updates();
    setup.Run();
    CHECK_EQUAL(updates, setup.cloud.Updates());
}

TEST(SaveChangedOnBothSidesIsLeftAsItIsWithoutAnAnswer)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0), setup.display.Question(0).find("Game One (BLES00001):\n"));
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(std::string("played there"), setup.Archive("BLES00001-SAVE")[0].content);
}

TEST(SaveChangedOnBothSidesIsDownloadedOnYes)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("played there"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
}

TEST(SaveChangedOnBothSidesIsLeftAsItIsWhenTheSecondQuestionGoesUnanswered)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    // No to the first; the app closes before the second is answered.
    setup.display.answers = {Answer::No};
    setup.Run();
    CHECK_EQUAL(std::size_t(2), setup.display.questions.size());
    CHECK_EQUAL(std::string("played there"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(SaveChangedOnBothSidesIsUploadedOnlyWhenAskedToo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    // Neither way: both copies stay, and the next sync asks again.
    setup.display.answers = {Answer::No, Answer::No};
    setup.Run();
    CHECK_EQUAL(std::string("played there"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(setup.display.Question(1).find("Replace the cloud's copy with this PS3's?") !=
          std::string::npos);
    // Not the cloud's, but this PS3's: it is uploaded.
    setup.display.answers = {Answer::No, Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("played here"), setup.Archive("BLES00001-SAVE")[0].content);
    setup.Run();
    CHECK_EQUAL(std::size_t(4), setup.display.questions.size());
}

TEST(SaveDeletedOnTheConsoleIsNotDownloadedAgainWithoutAnAnswer)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK(!setup.console.Exists(kSave));
    CHECK_EQUAL(std::size_t(2), setup.Archive("BLES00001-SAVE").size());
}

TEST(SaveDeletedOnTheConsoleComesBackOnYes)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(SaveDeletedOnTheConsoleStaysInTheCloudOnNoAndIsAskedAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.display.answers = {Answer::No};
    setup.Run();
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    CHECK(!setup.console.Exists(kSave));
    setup.Run();
    CHECK_EQUAL(std::size_t(2), setup.display.questions.size());
    CHECK(!setup.console.Exists(kSave));
}

TEST(SaveDeletedHereButPlayedOnElsewhereSaysSo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    other.Put(std::string(kSave) + "/DATA.BIN", "played there", kChanged);
    setup.Run(other, kSavedata);
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK(setup.display.Question(0).find("another PS3 has uploaded a newer copy") !=
          std::string::npos);
}

TEST(LongTitleFromTheCloudIsCut)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    // A title of 129 bytes whose last character, two bytes long, would be cut in half.
    const std::string title = std::string(127, 'a') + "\xc3\xa9";
    setup.cloud.SetDescription(id, title);
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0),
                setup.display.Question(0).find(std::string(127, 'a') + " (BLES00001):\n"));
}

TEST(SavesOfOneGameAreAskedAboutOnce)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSavedata) + "/BLES00001-SAVE2/DATA.BIN", "data-3", kWritten);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.DeleteSave("BLES00001-SAVE2");
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK(setup.display.Question(0).find("2 saves were deleted") != std::string::npos);
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(std::string("data-3"),
                setup.console.Content(std::string(kSavedata) + "/BLES00001-SAVE2/DATA.BIN"));
}

TEST(NoAnswerEndsTheQuestions)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.DeleteSave("BLUS00002-AUTO");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
}

TEST(GameWithoutATitleIsNamedByItsId)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLUS00002-AUTO");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0), setup.display.Question(0).find("BLUS00002:\n"));
}

TEST(ArchiveCarriesTheGameTitleForEveryConsole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    CHECK_EQUAL(std::string("Game One\n\n"),
                setup.cloud.Description(setup.ArchiveId("BLES00001-SAVE")));
    // The title comes from the cloud once the console has no PARAM.SFO left to read.
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0), setup.display.Question(0).find("Game One (BLES00001):\n"));
}

TEST(SaveTextsAreReadFromParamSfo)
{
    const SaveTexts texts =
        ReadSfoTexts(MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12\nPlayed: 10:00"},
                             TestOwner(1, 'a', "0123456789abcdef")));
    CHECK_EQUAL(std::string("Game One"), texts.title);
    CHECK_EQUAL(std::string("Chapter 3"), texts.subtitle);
    CHECK_EQUAL(std::string("Level 12\nPlayed: 10:00"), texts.detail);
    CHECK_EQUAL(std::string(), ReadSfoTexts(MakeSfo("Game One")).detail);
}

TEST(DescriptionKeepsTheTextsLineByLine)
{
    const SaveTexts texts{"Game\nOne", "Chapter\n3", "Level 12\nPlayed: 10:00"};
    const std::string description = DescribeSave(texts);
    CHECK_EQUAL(std::string("Game One\nChapter 3\nLevel 12\nPlayed: 10:00"), description);
    const SaveTexts read = ReadDescription(description);
    CHECK_EQUAL(std::string("Game One"), read.title);
    CHECK_EQUAL(std::string("Chapter 3"), read.subtitle);
    CHECK_EQUAL(texts.detail, read.detail);
    // Empty texts keep their lines, which tells the description from an older one.
    CHECK_EQUAL(std::string("Game One\n\n"), DescribeSave(SaveTexts{"Game One", "", ""}));
    CHECK_EQUAL(std::string("Sub"),
                ReadDescription(DescribeSave(SaveTexts{"", "Sub", ""})).subtitle);
    CHECK_EQUAL(std::string("Ends\n"),
                ReadDescription(DescribeSave(SaveTexts{"T", "", "Ends\n"})).detail);
    CHECK_EQUAL(std::string("Game One"),
                ReadDescription(DescribeSave(SaveTexts{"Game\rOne", "", ""})).title);
    // An older description is the title alone, which may run over two lines.
    CHECK_EQUAL(std::string("Game One"), ReadDescription("Game One").title);
    const SaveTexts older = ReadDescription("Game\nOne");
    CHECK_EQUAL(std::string("Game One"), older.title);
    CHECK_EQUAL(std::string(), older.subtitle);
}

TEST(ArchiveCarriesTheSaveTextsForEveryConsole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/PARAM.SFO",
                      MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12"},
                              TestOwner(1, 'a', "0123456789abcdef")),
                      kWritten);
    setup.Run();
    CHECK_EQUAL(std::string("Game One\nChapter 3\nLevel 12"),
                setup.cloud.Description(setup.ArchiveId("BLES00001-SAVE")));
}

TEST(TextIsCutWhereACharacterStarts)
{
    CHECK_EQUAL(std::string("abc"), CutText("abc", 5));
    // "é" is two bytes; a cut in its middle leaves it out whole.
    CHECK_EQUAL(std::string("a"), CutText("a\xc3\xa9", 2));
    CHECK_EQUAL(std::string("a\xc3\xa9"), CutText("a\xc3\xa9", 3));
}

TEST(GameTitleIsReadFromParamSfo)
{
    const std::string sfo = MakeSfo("Game One");
    CHECK_EQUAL(std::string("Game One"), ReadSfoTitle(sfo));
    CHECK_EQUAL(std::string(), ReadSfoTitle(sfo.substr(0, sfo.size() - 4)));
    CHECK_EQUAL(std::string(), ReadSfoTitle("sfo-1"));
}

TEST(FailedListingStopsTheSync)
{
    Setup setup;
    PutSaves(setup.console);
    setup.cloud.FailSearches(true);
    CHECK(!setup.Run());
    CHECK_EQUAL(1, setup.cloud.Creates());
}

TEST(SaveGoneFromTheCloudIsUploadedAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    for (const auto &item : setup.cloud.Items())
    {
        if (item.second.title == "BLES00001-SAVE.tar")
        {
            setup.cloud.Delete(item.first);
            break;
        }
    }
    setup.Run();
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
}

TEST(SaveGoneOnBothSidesIsForgotten)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::vector<TarFile> files = setup.Archive("BLES00001-SAVE");
    for (const auto &item : setup.cloud.Items())
    {
        if (item.second.title == "BLES00001-SAVE.tar")
        {
            setup.cloud.Delete(item.first);
            break;
        }
    }
    setup.console.Remove(std::string(kSave) + "/DATA.BIN");
    setup.console.Remove(std::string(kSave) + "/PARAM.SFO");
    setup.console.RemoveDirectory(kSave);
    setup.Run();
    // Without a base, an archive that turns up again is new to this console and is downloaded.
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime, MakeTar(files)});
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(OfTwoArchivesOfASaveTheBaseKeepsItsOwn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    std::string firstId;
    for (const auto &item : setup.cloud.Items())
    {
        if (item.second.title == "BLES00001-SAVE.tar")
        {
            firstId = item.first;
        }
    }
    setup.cloud.Delete(firstId);
    setup.Run();
    // Another console made an archive of the save under a lower id than this console's.
    setup.cloud.Store(firstId, TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime,
                                             MakeTar({{"DATA.BIN", "played there"}})});
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(DamagedArchiveLeavesTheSaveAlone)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    const std::string id =
        setup.cloud.Store(TestCloudItem{"BLES00003-NEW.tar", setup.rootId, octetMime, "not a tar"});
    setup.Run();
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/BLES00003-NEW"));
    // Without a base the next run tries again.
    setup.cloud.Store(id, TestCloudItem{"BLES00003-NEW.tar", setup.rootId, octetMime,
                                        MakeTar({{"DATA.BIN", "new"}})});
    setup.Run();
    CHECK_EQUAL(std::string("new"),
                setup.console.Content(std::string(kSavedata) + "/BLES00003-NEW/DATA.BIN"));
}

TEST(ArchiveDamagedOnTheWayLeavesTheSaveAlone)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    // A sound archive with bytes after its end still unpacks; only its MD5 tells.
    setup.cloud.Store(TestCloudItem{"BLES00003-NEW.tar", setup.rootId, octetMime,
                                    MakeTar({{"DATA.BIN", "new"}})});
    setup.cloud.DamageDownloads(true);
    setup.Run();
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/BLES00003-NEW"));
}

TEST(OnlySaveArchivesAreDownloadedAndOfTwoTheFirst)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime,
                                    MakeTar({{"DATA.BIN", "a copy"}})});
    setup.cloud.Store(TestCloudItem{"OWNS00001-PROFILE.tar", setup.rootId, octetMime,
                                    MakeTar({{"MARKER.DAT", "2"}})});
    setup.cloud.Store(
        TestCloudItem{"...tar", setup.rootId, octetMime, MakeTar({{"DATA.BIN", "outside"}})});
    setup.cloud.Store(TestCloudItem{"notes.txt", setup.rootId, octetMime, "notes"});
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!other.Exists(std::string(kSavedata) + "/OWNS00001-PROFILE"));
    CHECK(!other.Exists("/dev_hdd0/home/00000001/DATA.BIN"));
    CHECK(!other.Exists(std::string(kSavedata) + "/notes"));
}

TEST(DownloadCutShortIsDoneAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    // The run ended after one file of the save was written.
    other.Put(std::string(kSave) + "/DATA.BIN", "half", kChanged);
    SyncState state(other.Scratch() + "/state.json", other.Scratch() + "/state.backup");
    state.Load();
    SaveBase base = *state.Find("BLES00001-SAVE");
    base.downloading = true;
    state.Record("BLES00001-SAVE", base);
    setup.Run(other, kSavedata);
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(BrowserListsTheGamesWithTheirSaves)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSavedata) + "/BLES00001-SAVE2/DATA.BIN", "data-3", kWritten);
    setup.Run();
    Browsing browsing(setup, setup.console);
    const std::vector<CloudGame> games = browsing.browser.Games();
    CHECK_EQUAL(std::size_t(2), games.size());
    if (games.size() == 2)
    {
        // By name from A to Z: a game without a title goes by its ID.
        CHECK_EQUAL(std::string("BLUS00002"), games[0].label);
        CHECK_EQUAL(std::string("BLUS00002-AUTO"), games[0].saves.front());
        CHECK_EQUAL(std::string("Game One (BLES00001)"), games[1].label);
        CHECK_EQUAL(std::string("Game One"), games[1].name);
        CHECK_EQUAL(std::size_t(2), games[1].saves.size());
    }
    CHECK_EQUAL(setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE")).content.size(),
                static_cast<std::size_t>(browsing.browser.Save("BLES00001-SAVE").size));
}

TEST(BrowserTellsHowEachSaveIsOnTheConsole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    CHECK(Browsing(setup, other).browser.Status("BLES00001-SAVE") == SaveStatus::Missing);
    CHECK(Browsing(setup, setup.console).browser.Status("BLES00001-SAVE") == SaveStatus::Same);
    // Touched but the same content is still the cloud's copy.
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kChanged);
    CHECK(Browsing(setup, setup.console).browser.Status("BLES00001-SAVE") == SaveStatus::Same);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    CHECK(Browsing(setup, setup.console).browser.Status("BLES00001-SAVE") == SaveStatus::Different);
}

TEST(BrowserCopiesAMissingSaveToTheUserWithoutAsking)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Done);
    CHECK(setup.display.questions.empty());
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    // What was copied is the base, as after a sync.
    const SaveBase *base = browsing.state.Find("BLES00001-SAVE");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLES00001-SAVE") &&
          !base->downloading);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Exists);
}

TEST(BrowserNeverCopiesOverASaveOfTheSameName)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played here", kChanged);
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", CopyPlace{kSavedata, nullptr, &setup.registry,
                                                            false}) == Copied::Exists);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(setup.display.questions.empty());
}

TEST(SyncRegistersTheFoldersItDownloaded)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    // An upload writes no folder on the console.
    CHECK(setup.registry.folders.empty());
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK(setup.registry.folders ==
          (std::vector<std::string>{kSave, std::string(kSavedata) + "/BLUS00002-AUTO"}));
}

TEST(SyncRegistersNoFolderOfAFailedDownload)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.cloud.DamageDownloads(true);
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK(setup.registry.folders.empty());
}

TEST(BrowserRegistersOnlyTheSaveItCopied)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Done);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Exists);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});

    TestConsole third;
    third.MakeDirectories(kSavedata);
    setup.cloud.DamageDownloads(true);
    CHECK(Browsing(setup, third).browser.Copy("BLES00001-SAVE", own) == Copied::Failed);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});
}

TEST(CancelHintIsAskedForWithAFileThatTheWithdrawTakesAway)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/tmp");
    const std::string requestFile = "/dev_hdd0/tmp/owns_cancel_hint";
    CancelHintRequest hint(console, requestFile);
    hint.Ask();
    CHECK(console.Exists(requestFile));
    // Asked again as the bar shows again, it stays one ask.
    hint.Ask();
    CHECK_EQUAL(std::string(), console.Content(requestFile));
    hint.Withdraw();
    CHECK(!console.Exists(requestFile));
    // Nothing to take back is no failure.
    hint.Withdraw();
    CHECK(!console.Exists(requestFile));
}

TEST(RegisterRequestAddsALinePerFolder)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/tmp");
    const std::string requestFile = "/dev_hdd0/tmp/owns_register";
    SaveRegisterRequest request(console, requestFile);
    request.Register(kSave);
    request.Register(std::string(kSavedata) + "/BLUS00002-AUTO");
    CHECK_EQUAL(std::string(kSave) + "\n" + kSavedata + "/BLUS00002-AUTO\n",
                console.Content(requestFile));
}

namespace
{
const XmbPlace kXmbPlace{"/dev_hdd0/xmlhost/game_plugin/", "/dev_hdd0/game/OWNS00001/USRDIR/xmb/",
                         "/dev_hdd0/game/OWNS00001/USRDIR/act.txt", "/dev_hdd0/tmp/launch"};
const DateStyle kXmbDates{DateOrder::DayMonthYear, false, 0};
const XmbView kNewestByTitle{XmbSort::DateNewest, XmbGroup::ByTitle};

/** A save as XmbGames() lists it, with what a test looks at; its description is its subtitle. */
XmbSave ListedSave(const std::string &name, const std::string &title, const std::string &subtitle,
                   bool downloaded, const std::string &modified = "2026-01-01T10:00:00.000Z")
{
    XmbSave save;
    save.name = name;
    save.title = title;
    save.subtitle = subtitle;
    save.info = subtitle;
    save.modified = modified;
    save.titleId = TitleId(name);
    save.downloaded = downloaded;
    return save;
}

/** A file of the lists; empty when they have none of the name. */
std::string ListFile(const XmbLists &lists, const std::string &name)
{
    for (const XmbFile &file : lists.files)
    {
        if (file.name == name)
        {
            return file.content;
        }
    }
    return std::string();
}
} // namespace

TEST(XmbListsTheSavesWithTheirIcons)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/ICON0.PNG", "icon", kWritten);
    setup.Run();
    Browsing here(setup, setup.console);
    // By name: the game without a known title is named by its ID, which comes first.
    std::vector<XmbGame> games = XmbGames(here.browser, setup.console, kSavedata, kXmbDates);
    CHECK_EQUAL(std::size_t(2), games.size());
    if (games.size() == 2 && games[0].saves.size() == 1 && games[1].saves.size() == 1)
    {
        CHECK_EQUAL(std::string("BLUS00002"), games[0].title);
        CHECK_EQUAL(std::string("Game One"), games[1].title);
        CHECK_EQUAL(std::string("BLES00001"), games[1].titleId);
        // On the console without an icon of its own.
        const XmbSave &noIcon = games[0].saves[0];
        CHECK(noIcon.downloaded && noIcon.icon.empty());
        // On the console with its icon.
        const XmbSave &withIcon = games[1].saves[0];
        CHECK_EQUAL(std::string("Game One"), withIcon.title);
        // The game's ID is on its folder's row, not the save's.
        CHECK(withIcon.info.find("BLES00001") == std::string::npos);
        CHECK(withIcon.downloaded);
        CHECK_EQUAL(std::string(kSave) + "/ICON0.PNG", withIcon.icon);
        // Without a subtitle of its own the save goes by its folder's name.
        const CloudSave &cloudSave = here.browser.Save("BLES00001-SAVE");
        CHECK_EQUAL(std::string("BLES00001-SAVE"), withIcon.subtitle);
        CHECK_EQUAL(ShownTime(cloudSave.modified, kXmbDates), withIcon.updated);
        CHECK_EQUAL(ShownSize(cloudSave.size), withIcon.size);
        CHECK_EQUAL(withIcon.updated + "  " + withIcon.size, withIcon.info);
        CHECK_EQUAL(cloudSave.modified, withIcon.modified);
        CHECK_EQUAL(std::string("BLES00001"), withIcon.titleId);
    }
    else
    {
        CHECK(false);
    }
    // A save the console has otherwise counts as not downloaded, so it shows no icon.
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    Browsing changed(setup, setup.console);
    games = XmbGames(changed.browser, setup.console, kSavedata, kXmbDates);
    CHECK(games.size() == 2 && games[1].saves.size() == 1 && !games[1].saves[0].downloaded &&
          games[1].saves[0].icon.empty());
}

TEST(XmbListsCutTheCloudsLongTextsToAParamSfos)
{
    Setup setup;
    setup.cloud.Store(TestCloudItem{"BLES00009-A.tar", setup.rootId, octetMime, MakeTar({})});
    // A description from elsewhere may be any length; escaped, each of these characters doubles.
    const std::string subtitle(5000, '\t');
    const std::string detail(9000, '\\');
    setup.cloud.SetDescription(setup.ArchiveId("BLES00009-A"), "Game\n" + subtitle + "\n" + detail);
    setup.console.MakeDirectories(kSavedata);
    Browsing browsing(setup, setup.console);
    const std::vector<XmbGame> games =
        XmbGames(browsing.browser, setup.console, kSavedata, kXmbDates);
    CHECK(games.size() == 1 && games[0].saves.size() == 1);
    if (games.size() == 1 && games[0].saves.size() == 1)
    {
        CHECK_EQUAL(std::size_t(128), games[0].saves[0].subtitle.size());
        CHECK_EQUAL(std::size_t(1024), games[0].saves[0].detail.size());
    }
    // So every line of the rows' index fits the launcher plugin's line (plugin file_lines.h).
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    std::istringstream index(ListFile(lists, xmbRowsFile));
    std::size_t longest = 0;
    for (std::string line; std::getline(index, line);)
    {
        longest = std::max(longest, line.size());
    }
    CHECK(longest > 2 * 1024 && longest < 4095);
}

TEST(XmbListsKeepEveryIndexAndSelectionLineWithinThePluginsLine)
{
    // Texts from elsewhere of any length, each character one the index or XML escapes.
    const char backslash = 0x5c;
    const std::string longest(6000, backslash);
    const std::string quotes(6000, '"');
    XmbSave odd = ListedSave("BLES00001-" + std::string(5000, 'A'), longest, longest, false);
    odd.info = longest;
    odd.updated = longest;
    odd.size = longest;
    odd.detail = longest;
    XmbSave valid = ListedSave("BLES00001-SAVE", quotes, quotes, false);
    valid.detail = longest;
    const std::vector<XmbGame> games{XmbGame{longest, "BLES00001", {odd, valid}}};
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    std::size_t longestLine = 0;
    for (const auto &listed : lists.files)
    {
        if (listed.name != xmbRowsFile && listed.name.compare(0, 12, "owns_select_") != 0)
        {
            continue;
        }
        std::istringstream lines(listed.content);
        for (std::string line; std::getline(lines, line);)
        {
            longestLine = std::max(longestLine, line.size());
        }
    }
    CHECK(longestLine > 3000 && longestLine < 4095);
    // The XMB's own row and the index's record of it keep the same title and description, by
    // which the launcher plugin finds the row.
    const std::string saves = ListFile(lists, xmbGamesFile);
    const std::string index = ListFile(lists, xmbRowsFile);
    // The game's title: 128 backslashes on the XMB, escaped to 256 in the index.
    CHECK(saves.find("<String>" + std::string(128, backslash) + "</String>") != std::string::npos);
    const std::string tab(1, '\t');
    CHECK(index.find(tab + std::string(256, backslash) + tab) != std::string::npos);
    // The longest field, the detail, keeps 1024 bytes, escaped to 2048.
    CHECK(index.find(std::string(2048, backslash)) != std::string::npos);
    CHECK(index.find(std::string(2049, backslash)) == std::string::npos);
}

TEST(CopyProtectionIsReadFromTheSaveAttributes)
{
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    CHECK(ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 1)));
    CHECK(ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 0x21)));
    CHECK(!ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 0x20)));
    // No attributes, or no PARAM.SFO at all.
    CHECK(!ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner)));
    CHECK(!ReadSfoCopyProtected(std::string()));
    CHECK(!ReadSfoCopyProtected(std::string("not a PARAM.SFO at all, just some text")));
}

TEST(XmbListsRowsThatStartTheAppThroughTheLauncher)
{
    const XmbLists signedOut = MakeXmbLists(kXmbPlace, false, true, "", {}, kNewestByTitle);
    const std::string signedOutMenu = ListFile(signedOut, xmbMenuFile);
    CHECK(signedOutMenu.find("<String>msg_signin</String>") != std::string::npos);
    CHECK(signedOutMenu.find("msg_sync_with_server") == std::string::npos);
    CHECK(signedOutMenu.find("Cloud Storage") == std::string::npos);
    // Signed out, the app's folder row tells no account.
    CHECK(ListFile(signedOut, xmbFolderFile).find("<Pair key=\"info") == std::string::npos);
    CHECK(ListFile(signedOut, xmbRowsFile).empty());
    const XmbSave inCloud =
        ListedSave("BLES00001-SAVE", "Game One (BLES00001)", "Chapter \"3\" & more", false);
    const XmbSave downloaded = ListedSave("BLES00001-AUTO", "Game One (BLES00001)", "Auto", true);
    const XmbSave other = ListedSave("BLUS00002-SAVE", "Game Two", "Two", false);
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "3.2 GB / 15 GB",
                                        {XmbGame{"Game One", "BLES00001", {inCloud, downloaded}},
                                         XmbGame{"Game Two", "BLUS00002", {other}}},
                                        kNewestByTitle, "Name (m•••l@gmail.com)");
    const std::string folder = ListFile(lists, xmbFolderFile);
    const std::string menu = ListFile(lists, xmbMenuFile);
    const std::string saves = ListFile(lists, xmbSavesFile);
    const std::string games = ListFile(lists, xmbGamesFile);
    CHECK(folder.find("src=\"xmb://localhost/dev_hdd0/xmlhost/game_plugin/owns_menu.xml#") !=
          std::string::npos);
    CHECK(menu.find("<Pair key=\"title_rsc\"><String>msg_sync_with_server</String>") !=
          std::string::npos);
    CHECK(menu.find("msg_signout") != std::string::npos);
    CHECK(menu.find("msg_signin") == std::string::npos);
    // Only the USB row has a description of the app's own, and the saves in the cloud tell how full
    // the Google storage is; the others have none.
    CHECK(menu.find("Uploads the saves on a USB drive") != std::string::npos);
    const std::size_t firstInfo = menu.find("<Pair key=\"info\">");
    const std::size_t secondInfo = menu.find("<Pair key=\"info\">", firstInfo + 1);
    CHECK(secondInfo != std::string::npos &&
          menu.find("<Pair key=\"info\">", secondInfo + 1) == std::string::npos);
    CHECK(folder.find("<String>Cloud Save Utility</String>") != std::string::npos);
    // Under its title, the signed-in Google account, its address masked.
    CHECK(folder.find("<Pair key=\"info\"><String>Name (m•••l@gmail.com)"
                      "</String>") != std::string::npos);
    // The rows show the system's icons.
    CHECK(menu.find("<String>tex_loading_icon</String>") != std::string::npos);
    CHECK(menu.find("<String>item_tex_usb_connection</String>") != std::string::npos);
    CHECK(menu.find("<String>tex_Avatar_Default</String>") != std::string::npos);
    // The saves in the cloud come first, sign out last.
    CHECK(menu.find("<String>Cloud Storage</String>") < menu.find("msg_sync_with_server"));
    // The row that copies the console's saves to the cloud is next to the saves in the cloud; the
    // launcher plugin takes X on it, so it runs no script.
    CHECK(menu.find("<String>Cloud Storage</String>") <
          menu.find("<String>Copy to Cloud Storage</String>"));
    CHECK(menu.find("Copy to Cloud Storage") < menu.find("msg_sync_with_server"));
    CHECK(menu.find("msg_copy_plural") == std::string::npos);
    CHECK(menu.find("owns_upload.bat") == std::string::npos);
    CHECK(menu.find("msg_usb") < menu.find("msg_signout"));
    // The saves in the cloud tell how full the Google storage is.
    CHECK(menu.find("<String>3.2 GB / 15 GB</String>") != std::string::npos);
    // The saves are in a folder of their own, in a file of their own, a folder per game, whose
    // saves are in yet another file.
    CHECK(menu.find("owns_saves.xml#") != std::string::npos);
    CHECK(menu.find("Game One") == std::string::npos);
    CHECK(saves.find("<String>Game One</String>") != std::string::npos);
    CHECK(saves.find("<String>BLES00001 | 2 saves</String>") != std::string::npos);
    CHECK(saves.find("<String>BLUS00002 | 1 save</String>") != std::string::npos);
    CHECK(saves.find("owns_games.xml#owns_game_1_view") != std::string::npos);
    CHECK(saves.find("BLES00001-SAVE") == std::string::npos);
    CHECK(games.find("<View id=\"owns_game_0_view\">") < games.find("Game One (BLES00001)"));
    CHECK(games.find("Game One (BLES00001)") < games.find("<View id=\"owns_game_1_view\">"));
    CHECK(games.find("<String>tex_album_icon</String>") != std::string::npos);
    CHECK(games.find("<String>item_tex_ps3util</String>") != std::string::npos);
    // The saves' keys run on from game to game.
    CHECK(games.find("key=\"owns_save_2\"") > games.find("owns_game_1_view"));
    // The texts are escaped. A save's row starts nothing, as its options menu acts on it.
    CHECK(games.find("Chapter &quot;3&quot; &amp; more") != std::string::npos);
    CHECK(games.find("/play.ps3") == std::string::npos);
    // A row that acts runs its script, which leaves its action and starts the app: webMAN does
    // not write files for the XMB in its user mode, but its scripts do.
    CHECK(menu.find("<String>/play.ps3/dev_hdd0/game/OWNS00001/USRDIR/xmb/owns_sync.bat"
                    "</String>") != std::string::npos);
    bool syncScript = false;
    for (const XmbScript &script : lists.scripts)
    {
        syncScript = syncScript || (script.key == "owns_sync" && script.action == xmbSync);
        CHECK(script.key.compare(0, 10, "owns_save_") != 0);
    }
    CHECK(syncScript);
    CHECK_EQUAL(std::string("del /dev_hdd0/game/OWNS00001/USRDIR/act.txt\n"
                            "logfile /dev_hdd0/game/OWNS00001/USRDIR/act.txt\n"
                            "log sync\ndel /dev_hdd0/tmp/launch\n"
                            "logfile /dev_hdd0/tmp/launch\nlog launch\n"),
                XmbScriptText(kXmbPlace, XmbScript{"owns_sync", xmbSync}));
}

namespace
{
const LauncherPlace kLauncherPlace{"/dev_hdd0/game/OWNS00001/USRDIR/plugins/launcher.sprx",
                                   "/dev_hdd0/plugins/launcher.sprx", "/dev_hdd0/boot_plugins.txt",
                                   "/dev_hdd0/game/OWNS00001/USRDIR/boot_plugins.bak"};
} // namespace

TEST(BootListGetsThePluginLineOnceAndKeepsTheOthers)
{
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx";
    CHECK_EQUAL(std::string("/p.sprx\r\n"), WithBootLine("", "/p.sprx"));
    // A last line without its end is ended before the plugin's goes after it.
    CHECK_EQUAL(webman + "\r\n/p.sprx\r\n", WithBootLine(webman, "/p.sprx"));
    CHECK_EQUAL(webman + "\n/p.sprx\r\n", WithBootLine(webman + "\n", "/p.sprx"));
    // A list that names the plugin already, whatever its line end, stays as it is.
    const std::string listed = "/p.sprx \r\n" + webman;
    CHECK_EQUAL(listed, WithBootLine(listed, "/p.sprx"));
    CHECK_EQUAL(webman + "\r\n/p.sprx.old\r\n/p.sprx\r\n",
                WithBootLine(webman + "\r\n/p.sprx.old\r\n", "/p.sprx"));
}

TEST(LauncherIsInstalledOnceAndAgainWhenTheAppBringsAnother)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin 1", kWritten);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace) == LauncherSetup::Changed);
    std::string content;
    CHECK(console.Read(kLauncherPlace.installed, content) && content == "plugin 1");
    CHECK(console.Read(kLauncherPlace.bootList, content) &&
          content == webman + "/dev_hdd0/plugins/launcher.sprx\r\n");
    // The list as it was is kept before the plugin's line is added.
    CHECK(console.Read(kLauncherPlace.bootListBackup, content) && content == webman);
    CHECK(SetUpLauncher(console, kLauncherPlace) == LauncherSetup::Unchanged);
    // An update brings another plugin; the backup stays the list from before the first.
    console.Put(kLauncherPlace.bundled, "plugin 2", kWritten);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace) == LauncherSetup::Changed);
    CHECK(console.Read(kLauncherPlace.installed, content) && content == "plugin 2");
    CHECK(console.Read(kLauncherPlace.bootListBackup, content) && content == webman);
}

TEST(LauncherOnAConsoleWithoutABootListStartsOne)
{
    TestConsole console;
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace) == LauncherSetup::Changed);
    std::string content;
    CHECK(console.Read(kLauncherPlace.bootList, content) &&
          content == "/dev_hdd0/plugins/launcher.sprx\r\n");
    CHECK(!console.Exists(kLauncherPlace.bootListBackup));
    // An app built without the plugin leaves everything as it is.
    TestConsole without;
    CHECK(SetUpLauncher(without, kLauncherPlace) == LauncherSetup::Failed);
    CHECK(!without.Exists(kLauncherPlace.bootList));
}

TEST(NoticesTellResultsAndProblemsApart)
{
    // A result without the system's words is shown in the app's own, on one line.
    CHECK_EQUAL(std::string("The sync was stopped. Try again."),
                NotificationLine(Result("The sync was stopped.\nTry again.")));
    CHECK(!Result("Signed in.").problem);
    CHECK(Problem("Cannot reach Google.").problem);
    CHECK(ShownResult("BLES00001-SAVE", RemoveResult::Failed).problem);
    CHECK_EQUAL(std::string("{explore_plugin:msg_deleted}"),
                NotificationLine(ShownResult("BLES00001-SAVE", RemoveResult::Removed)));
}

TEST(FreeSpaceReadsInNumbersAloneAsTheSystemsOnlineStorage)
{
    const unsigned long long gigabyte = 1024ULL * 1024 * 1024;
    CHECK_EQUAL(std::string("11.8 GB / 15 GB"), ShownFreeSpace(gigabyte * 32 / 10, 15 * gigabyte));
    CHECK_EQUAL(std::string("850 MB / 1 GB"),
                ShownFreeSpace(gigabyte - 850ULL * 1024 * 1024, gigabyte));
    CHECK_EQUAL(std::string("2047 GB / 2048 GB"), ShownFreeSpace(gigabyte, 2048 * gigabyte));
    // Over its limit: nothing free.
    CHECK_EQUAL(std::string("0 MB / 15 GB"), ShownFreeSpace(16 * gigabyte, 15 * gigabyte));
    // A storage without a limit has no free space to tell.
    CHECK(ShownFreeSpace(gigabyte * 75 / 10, 0).empty());
}

TEST(AccountShowsItsNameAndItsAddressWithTheLocalPartHidden)
{
    const std::string dots = "•••";
    CHECK_EQUAL("m" + dots + "l@gmail.com", MaskedEmail("meszoly.laszlo.mail@gmail.com"));
    CHECK_EQUAL("a" + dots + "c@x.hu", MaskedEmail("abc@x.hu"));
    // One or two letters keep their first alone, so that none is left whole.
    CHECK_EQUAL("a" + dots + "@x.hu", MaskedEmail("ab@x.hu"));
    CHECK_EQUAL("a" + dots + "@x.hu", MaskedEmail("a@x.hu"));
    // A letter of more than one byte is kept whole; the domain is never hidden.
    CHECK_EQUAL("é" + dots + "ü@sub.example.com", MaskedEmail("éva.mü@sub.example.com"));
    CHECK(MaskedEmail("").empty());
    CHECK_EQUAL("Mészöly László (m" + dots + "l@gmail.com)",
                ShownAccount("Mészöly László", "meszoly.l@gmail.com"));
    // Without a name, the masked address alone; without an address, the name alone.
    CHECK_EQUAL("m" + dots + "l@gmail.com", ShownAccount("", "meszoly.l@gmail.com"));
    CHECK_EQUAL(std::string("Name"), ShownAccount("Name", ""));
    CHECK(ShownAccount("", "").empty());
}

TEST(XmbListsWithoutWebmanOnlyListTheSaves)
{
    const XmbSave save = ListedSave("BLES00001-SAVE", "Game One", "Save", false);
    const XmbLists lists =
        MakeXmbLists(kXmbPlace, true, false, "", {XmbGame{"Game One", "BLES00001", {save}}},
                     XmbView{XmbSort::Title, XmbGroup::All});
    const std::string menu = ListFile(lists, xmbMenuFile);
    CHECK(menu.find("Install webMAN MOD") != std::string::npos);
    CHECK(menu.find("msg_sync_with_server") == std::string::npos);
    CHECK(menu.find("Cloud Storage") != std::string::npos);
    // The launcher plugin, not webMAN, takes X on the row that copies saves to the cloud.
    CHECK(menu.find("Copy to Cloud Storage") != std::string::npos);
    CHECK(ListFile(lists, XmbSavesVariant(kNewestByTitle)).find("Game One") != std::string::npos);
    CHECK(ListFile(lists, xmbSavesFile).find("Save") != std::string::npos);
    CHECK(ListFile(lists, xmbSavesFile).find("/play.ps3") == std::string::npos);
    CHECK(lists.scripts.empty());
}

TEST(XmbFolderGoesAfterTheSavedDataUtilityOnce)
{
    const std::string entry = XmbCategoryEntry(kXmbPlace);
    std::string category =
        "<XMBML>\r\n\t<View id=\"root\">\r\n\t\t<Items>\r\n"
        "\t\t\t<Query class=\"type:x-xmb/folder-pixmap\"\r\n"
        "\t\t\t\tkey=\"seg_sdps3\"\r\n\t\t\t\tsrc=\"#seg_sdps3\"\r\n\t\t\t\t/>\r\n"
        "\t\t\t<Query key=\"seg_welcome\"/>\r\n";
    CHECK(AddXmbCategoryEntry(category, entry));
    const std::size_t utility = category.find("key=\"seg_sdps3\"");
    const std::size_t ours = category.find("key=\"owns_root\"");
    CHECK(utility < ours && ours < category.find("key=\"seg_welcome\""));
    // The file's own line ends.
    CHECK(
        category.find("/>\r\n\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"owns_root\"") !=
        std::string::npos);
    CHECK(!AddXmbCategoryEntry(category, entry));
    // Every view that lists the utility gets the folder, as the XMB shows one or another.
    std::string twoViews = "<View id=\"root\"><Items><Query key=\"seg_sdps3\"/>\n"
                           "<View id=\"root_for_BDU\"><Items><Query key=\"seg_sdps3\"/>\n";
    CHECK(AddXmbCategoryEntry(twoViews, entry));
    CHECK(twoViews.find("owns_root") != twoViews.rfind("owns_root"));
    // Without the utility it goes first; without the Game column's view, nowhere.
    std::string bare = "<View id=\"root\">\n\t\t<Items>\n\t\t\t<Query key=\"seg_gamedata\"/>\n";
    CHECK(AddXmbCategoryEntry(bare, entry));
    CHECK(bare.find("owns_root") < bare.find("seg_gamedata"));
    std::string none = "<XMBML></XMBML>";
    CHECK(!AddXmbCategoryEntry(none, entry));
}

namespace
{
const XmbSort kAllSorts[] = {XmbSort::DateNewest, XmbSort::Title};
const XmbGroup kAllGroups[] = {XmbGroup::ByTitle, XmbGroup::All};

/** The keys' numbers of the save rows of a class in a text, in their order, such as "0,2,1". */
std::string SaveKeyOrder(const std::string &file,
                         const std::string &rowClass = "type:x-xmb/module-action")
{
    const std::string row = "<Item class=\"" + rowClass + "\" key=\"owns_save_";
    std::string order;
    for (std::size_t at = file.find(row); at != std::string::npos; at = file.find(row, at + 1))
    {
        const std::size_t digits = at + row.size();
        order += (order.empty() ? "" : ",") + file.substr(digits, file.find('"', digits) - digits);
    }
    return order;
}

/** A row's attribute table in a list file; empty when it has none of the key. */
std::string RowTable(const std::string &file, const std::string &key)
{
    const std::size_t start = file.find("<Table key=\"" + key + "\">");
    return start == std::string::npos ? std::string()
                                      : file.substr(start, file.find("</Table>", start) - start);
}

/** Where a file is in the order the lists are written; past the end when they lack it. */
std::size_t FileIndex(const XmbLists &lists, const std::string &name)
{
    std::size_t index = 0;
    while (index < lists.files.size() && lists.files[index].name != name)
    {
        ++index;
    }
    return index;
}

/** A text with every from replaced by to. */
std::string Replaced(std::string text, const std::string &from, const std::string &to)
{
    for (std::size_t at = text.find(from); at != std::string::npos;
         at = text.find(from, at + to.size()))
    {
        text.replace(at, from.size(), to);
    }
    return text;
}

/**
 * Two games whose saves sort apart in every order. By title, newest first, the keys go: Alpha's
 * Zeta 0, Alpha's Beta 1, beta's Alpha 2.
 */
std::vector<XmbGame> SortableGames()
{
    return {
        XmbGame{"Alpha",
                "BLES00001",
                {ListedSave("BLES00001-A", "Alpha", "Zeta", false, "2026-03-01T10:00:00.000Z"),
                 ListedSave("BLES00001-B", "Alpha", "Beta", true, "2026-01-01T10:00:00.000Z")}},
        XmbGame{"beta",
                "BLUS00002",
                {ListedSave("BLUS00002-C", "beta", "Alpha", false, "2026-02-01T10:00:00.000Z")}}};
}
} // namespace

TEST(XmbViewIsReadFromTheLettersThePluginWrites)
{
    const XmbView newest = ParseXmbView("dt");
    CHECK(newest.sort == XmbSort::DateNewest && newest.group == XmbGroup::ByTitle);
    const XmbView title = ParseXmbView("ta\r\n");
    CHECK(title.sort == XmbSort::Title && title.group == XmbGroup::All);
    // A sort no longer offered, as an older launcher plugin kept it, is newest first; the group
    // stays.
    for (const char *text : {"oa", "sa", "xa"})
    {
        const XmbView view = ParseXmbView(text);
        CHECK(view.sort == XmbSort::DateNewest && view.group == XmbGroup::All);
    }
    const XmbView noGroup = ParseXmbView("tx");
    CHECK(noGroup.sort == XmbSort::Title && noGroup.group == XmbGroup::ByTitle);
    // A text of no letter known, or not of two, is the view before the user chose one.
    for (const char *text : {"", "d", "dta", "DT"})
    {
        const XmbView view = ParseXmbView(text);
        CHECK(view.sort == XmbSort::DateNewest && view.group == XmbGroup::ByTitle);
    }
}

TEST(XmbVariantsAreAsLongAsTheListsOwnFilesAndAllWritten)
{
    CHECK_EQUAL(std::string("owns_m_ta.xml"),
                XmbMenuVariant(XmbView{XmbSort::Title, XmbGroup::All}));
    CHECK_EQUAL(std::string("owns_sa_dt.xml"), XmbSavesVariant(kNewestByTitle));
    CHECK_EQUAL(std::string("owns_ga_tt.xml"), XmbGamesVariant(XmbSort::Title));
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    std::vector<std::string> names;
    for (const XmbSort sort : kAllSorts)
    {
        CHECK_EQUAL(std::string(xmbGamesFile).size(), XmbGamesVariant(sort).size());
        names.push_back(XmbGamesVariant(sort));
        for (const XmbGroup group : kAllGroups)
        {
            const XmbView view{sort, group};
            CHECK_EQUAL(std::string(xmbMenuFile).size(), XmbMenuVariant(view).size());
            CHECK_EQUAL(std::string(xmbSavesFile).size(), XmbSavesVariant(view).size());
            names.push_back(XmbMenuVariant(view));
            names.push_back(XmbSavesVariant(view));
            // Each menu opens its own view's saves, which are written before it.
            CHECK(ListFile(lists, XmbMenuVariant(view))
                      .find(XmbSavesVariant(view) + "#owns_saves_view") != std::string::npos);
            CHECK(FileIndex(lists, XmbSavesVariant(view)) < FileIndex(lists, XmbMenuVariant(view)));
            CHECK(FileIndex(lists, XmbGamesVariant(sort)) <
                  FileIndex(lists, XmbSavesVariant(view)));
        }
    }
    for (const XmbSort sort : kAllSorts)
    {
        for (const char *titleId : {"", "BLES00001", "BLUS00002"})
        {
            names.push_back(XmbSelectView(sort, titleId) + ".xml");
        }
    }
    names.insert(names.end(),
                 {xmbFolderFile, xmbMenuFile, xmbSavesFile, xmbGamesFile, xmbRowsFile});
    std::vector<std::string> written;
    for (const XmbFile &file : lists.files)
    {
        written.push_back(file.name);
    }
    std::sort(names.begin(), names.end());
    std::sort(written.begin(), written.end());
    CHECK(names == written);
    CHECK(FileIndex(lists, xmbGamesFile) < FileIndex(lists, xmbSavesFile));
    CHECK(FileIndex(lists, xmbSavesFile) < FileIndex(lists, xmbMenuFile));
    CHECK(FileIndex(lists, xmbMenuFile) < FileIndex(lists, xmbFolderFile));
}

TEST(XmbAllSavesAreListedInOneListInEverySortWithTheSameRows)
{
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    const auto all = [&lists](XmbSort sort)
    { return ListFile(lists, XmbSavesVariant(XmbView{sort, XmbGroup::All})); };
    CHECK_EQUAL(std::string("0,2,1"), SaveKeyOrder(all(XmbSort::DateNewest)));
    // By title whatever its case, then by subtitle.
    CHECK_EQUAL(std::string("1,0,2"), SaveKeyOrder(all(XmbSort::Title)));
    CHECK(all(XmbSort::Title).find("owns_game_") == std::string::npos);
    // A save's row is the same in every view, so its key stays.
    const std::string zeta = RowTable(all(XmbSort::DateNewest), "owns_save_0");
    CHECK(zeta.find("<String>Zeta</String>") != std::string::npos);
    for (const XmbSort sort : kAllSorts)
    {
        CHECK_EQUAL(zeta, RowTable(all(sort), "owns_save_0"));
        CHECK_EQUAL(zeta, RowTable(ListFile(lists, XmbGamesVariant(sort)), "owns_save_0"));
    }
}

TEST(XmbSavesToChooseFromAreListedForAllAndPerGameInEverySort)
{
    std::vector<XmbGame> games = SortableGames();
    games[0].saves[1].icon = "/dev_hdd0/home/00000001/savedata/BLES00001-B/ICON0.PNG";
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    const char selectClass[] = "type:x-xcb/savedata-ps3delegate";
    // Each view is the one view of a file of its own, named after it.
    const auto view = [&lists](XmbSort sort, const std::string &titleId)
    {
        const std::string id = XmbSelectView(sort, titleId);
        const std::string file = ListFile(lists, id + ".xml");
        const std::size_t start = file.find("<View id=\"" + id + "\">");
        return start == std::string::npos || file.find("<View ", start + 1) != std::string::npos
                   ? std::string()
                   : file.substr(start, file.find("</View>", start) - start);
    };
    const std::string file = ListFile(lists, XmbSelectView(XmbSort::DateNewest) + ".xml");
    CHECK_EQUAL(std::string("owns_select_d"), XmbSelectView(XmbSort::DateNewest));
    CHECK_EQUAL(std::string("owns_select_t_BLES00001"), XmbSelectView(XmbSort::Title, "BLES00001"));
    // The rows come as the XMB's lists have them in the same sort.
    CHECK_EQUAL(std::string("0,2,1"), SaveKeyOrder(view(XmbSort::DateNewest, ""), selectClass));
    CHECK_EQUAL(std::string("1,0,2"), SaveKeyOrder(view(XmbSort::Title, ""), selectClass));
    CHECK_EQUAL(std::string("0,1"),
                SaveKeyOrder(view(XmbSort::DateNewest, "BLES00001"), selectClass));
    CHECK_EQUAL(std::string("1,0"), SaveKeyOrder(view(XmbSort::Title, "BLES00001"), selectClass));
    CHECK_EQUAL(std::string("2"), SaveKeyOrder(view(XmbSort::Title, "BLUS00002"), selectClass));
    // A save with an icon of its own names the folder it is in; one without names a folder that
    // holds no save, so the system's image shows.
    const std::string withIcon = RowTable(file, "owns_save_1");
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Common.title\"><String>Alpha</String>") !=
          std::string::npos);
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Ps3SaveData.subTitle\"><String>Beta</String>") !=
          std::string::npos);
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Common.dirPath\">"
                        "<String>/dev_hdd0/home/00000001/savedata</String>") != std::string::npos);
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Common.fileName\"><String>BLES00001-B</String>") !=
          std::string::npos);
    CHECK(RowTable(file, "owns_save_0")
              .find("<Pair key=\"Ps3SaveData:Common.dirPath\">"
                    "<String>/dev_hdd0/xmlhost/game_plugin</String>") != std::string::npos);
    // The XMB's own lists never have the class: there it would open the system's options menu.
    for (const XmbFile &listed : lists.files)
    {
        CHECK(listed.name.compare(0, 12, "owns_select_") == 0 ||
              listed.content.find(selectClass) == std::string::npos);
    }
    // Signed out there are no saves to choose from.
    const XmbLists signedOut = MakeXmbLists(kXmbPlace, false, true, "", {}, kNewestByTitle);
    CHECK(ListFile(signedOut, XmbSelectView(XmbSort::DateNewest) + ".xml").find("<Item ") ==
          std::string::npos);
}

TEST(XmbSavesToChooseFromLeaveOutNamesNoSaveFolderCanHave)
{
    std::vector<XmbGame> games = SortableGames();
    // From the cloud a file of any name can come; only a console's save folder name is taken.
    for (const char *odd : {"BLES00001-A&B<C>\"'", "BLES00001-lower",
                            "BLES00001-ABCDEFGHIJKLMNOPQRSTUV", "BLES00001/../X", ""})
    {
        games[0].saves.push_back(
            ListedSave(odd, "Alpha", "Odd", false, "2026-04-01T10:00:00.000Z"));
    }
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    for (const XmbSort sort : kAllSorts)
    {
        for (const char *titleId : {"", "BLES00001"})
        {
            const std::string file = ListFile(lists, XmbSelectView(sort, titleId) + ".xml");
            CHECK(file.find("Odd") == std::string::npos);
            CHECK(file.find("<String>BLES00001-A</String>") != std::string::npos);
        }
    }
    // Nor does a game's ID that no save folder name starts with name a file.
    games.push_back(XmbGame{"Odd game", "../SYS", {ListedSave("../SYSTEM", "Odd", "Odd", false)}});
    const XmbLists withOddGame = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    for (const auto &listed : withOddGame.files)
    {
        CHECK(listed.name.find('/') == std::string::npos);
    }
    // The XMB's own lists still show them, as before.
    bool shown = false;
    for (const auto &listed : lists.files)
    {
        shown = shown || (listed.name.compare(0, 12, "owns_select_") != 0 &&
                          listed.content.find("BLES00001-lower") != std::string::npos);
    }
    CHECK(shown);
}

TEST(XmbSavesToChooseFromOfALargeLibraryAreSmallFilesAView)
{
    std::vector<XmbGame> games;
    for (int g = 0; g < 100; ++g)
    {
        char titleId[16];
        std::snprintf(titleId, sizeof titleId, "BLES%05d", g);
        XmbGame game{std::string("Game ") + titleId, titleId, {}};
        for (int s = 0; s < 20; ++s)
        {
            char name[32];
            std::snprintf(name, sizeof name, "%s-SLOT%02d", titleId, s);
            game.saves.push_back(ListedSave(name, game.title, std::string("Slot ") + name, false,
                                            "2026-04-01T10:00:00.000Z"));
        }
        games.push_back(game);
    }
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    const std::string all = ListFile(lists, XmbSelectView(XmbSort::DateNewest) + ".xml");
    // 2000 saves: the view of all is one file the plugin reads alone, a part at a time.
    std::size_t rows = 0;
    for (std::size_t at = all.find("<Item "); at != std::string::npos;
         at = all.find("<Item ", at + 1))
    {
        ++rows;
    }
    CHECK_EQUAL(std::size_t(2000), rows);
    CHECK(all.size() < 1024 * 1024);
    // A game's view holds that game's saves only.
    const std::string one = ListFile(lists, XmbSelectView(XmbSort::Title, "BLES00042") + ".xml");
    CHECK(one.find("BLES00042-SLOT19") != std::string::npos);
    CHECK(one.find("BLES00041-") == std::string::npos && one.size() < 16 * 1024);
}

TEST(XmbFilesOfOlderListsAreStaleAndNoOthers)
{
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    std::vector<std::string> present{"owns_select.xml", "owns_select_d.xml",
                                     "owns_select_d_GONE00001.xml", "owns_select_o.xml",
                                     XmbSelectView(XmbSort::Title, "BLES00001") + ".xml"};
    // The views of the sorts the lists offered before: oldest first and by size.
    for (const char *old : {"owns_m_ot.xml", "owns_m_sa.xml", "owns_sa_oa.xml", "owns_sa_st.xml",
                            "owns_ga_ot.xml", "owns_ga_st.xml"})
    {
        present.push_back(old);
    }
    // Every file of these lists stays, and so does anything not of the lists' naming.
    for (const XmbFile &file : lists.files)
    {
        present.push_back(file.name);
    }
    for (const char *other : {"owns_m_ot.txt", "owns_m_", "owns_mine.xml", "owns_saves.xml.bak",
                              "notes.xml", "xmb_view.txt"})
    {
        present.push_back(other);
    }
    CHECK(StaleXmbFiles(present, lists) ==
          (std::vector<std::string>{"owns_select.xml", "owns_select_d_GONE00001.xml",
                                    "owns_select_o.xml", "owns_m_ot.xml", "owns_m_sa.xml",
                                    "owns_sa_oa.xml", "owns_sa_st.xml", "owns_ga_ot.xml",
                                    "owns_ga_st.xml"}));
}

TEST(XmbGamesAreFoldersByTitleWithTheirSavesInEverySort)
{
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    const std::string byTitle =
        ListFile(lists, XmbSavesVariant(XmbView{XmbSort::Title, XmbGroup::ByTitle}));
    CHECK(SaveKeyOrder(byTitle).empty());
    CHECK(byTitle.find("owns_ga_tt.xml#owns_game_0_view") != std::string::npos);
    CHECK(byTitle.find("owns_ga_tt.xml#owns_game_1_view") != std::string::npos);
    CHECK(byTitle.find("<String>Alpha</String>") < byTitle.find("<String>beta</String>"));
    // Within a game the saves go by the sort; its saves share the title, so they go by subtitle.
    const auto alpha = [&lists](XmbSort sort)
    {
        const std::string file = ListFile(lists, XmbGamesVariant(sort));
        return SaveKeyOrder(file.substr(0, file.find("owns_game_1_view")));
    };
    CHECK_EQUAL(std::string("0,1"), alpha(XmbSort::DateNewest));
    CHECK_EQUAL(std::string("1,0"), alpha(XmbSort::Title));
    CHECK_EQUAL(std::string("1,0,2"),
                SaveKeyOrder(ListFile(lists, XmbGamesVariant(XmbSort::Title))));
}

TEST(XmbListsOwnFilesHoldTheChosenViewAndOpenEachOther)
{
    const XmbView all{XmbSort::Title, XmbGroup::All};
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), all);
    CHECK_EQUAL(Replaced(ListFile(lists, XmbMenuVariant(all)), XmbSavesVariant(all), xmbSavesFile),
                ListFile(lists, xmbMenuFile));
    CHECK_EQUAL(ListFile(lists, XmbSavesVariant(all)), ListFile(lists, xmbSavesFile));
    CHECK_EQUAL(ListFile(lists, XmbGamesVariant(XmbSort::Title)), ListFile(lists, xmbGamesFile));
    const XmbView grouped{XmbSort::Title, XmbGroup::ByTitle};
    const XmbLists other = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), grouped);
    CHECK_EQUAL(Replaced(ListFile(other, XmbSavesVariant(grouped)), XmbGamesVariant(XmbSort::Title),
                         xmbGamesFile),
                ListFile(other, xmbSavesFile));
    CHECK_EQUAL(ListFile(other, XmbGamesVariant(XmbSort::Title)), ListFile(other, xmbGamesFile));
    CHECK(ListFile(other, xmbFolderFile).find(std::string(xmbMenuFile) + "#") != std::string::npos);
}

TEST(XmbRowsIndexTellsTheTextsOfEachRow)
{
    XmbSave save = ListedSave("BLES00001-SAVE", "Tab\tGame", "Sub\\way", true);
    save.info = "1/1/2026  10:00  64 KB";
    save.updated = "1/1/2026  10:00";
    save.size = "64 KB";
    save.detail = "Line 1\nLine 2";
    const XmbLists lists =
        MakeXmbLists(kXmbPlace, true, true, "11.8 GB / 15 GB",
                     {XmbGame{"Tab\tGame", "BLES00001", {save}}}, kNewestByTitle);
    // A backslash, a tab and a line break in a field are escaped; tabs separate the fields. The
    // saves in the cloud's row comes first, with no title: the system names it.
    CHECK_EQUAL(std::string("C\towns_cloud\t\t\t11.8 GB / 15 GB\n"
                            "U\towns_upload\t\t\t\n"
                            "G\towns_game_0\tBLES00001\tTab\\tGame\tBLES00001 | 1 save\t1\n"
                            "S\towns_save_0\tBLES00001-SAVE\tTab\\tGame\t"
                            "1/1/2026  10:00  64 KB\tSub\\\\way\t1/1/2026  10:00\t"
                            "64 KB\tLine 1\\nLine 2\tBLES00001\n"),
                ListFile(lists, xmbRowsFile));
}

TEST(XmbSaveCarriesItsDetailWithoutTheLineBreaksAfterIt)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/PARAM.SFO",
                      MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12\nBoss\n\n"},
                              TestOwner(1, 'a', "0123456789abcdef")),
                      kWritten);
    setup.Run();
    Browsing here(setup, setup.console);
    const std::vector<XmbGame> games = XmbGames(here.browser, setup.console, kSavedata, kXmbDates);
    CHECK(games.size() == 2 && games[1].saves.size() == 1 &&
          games[1].saves[0].subtitle == "Chapter 3" &&
          games[1].saves[0].detail == "Level 12\nBoss");
}

TEST(ArchiveMadeAnewIsNotTakenForAChangeOfTheSave)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    // Another account after a sign-out, or another console, has an archive of its own.
    setup.cloud.Delete(setup.ArchiveId("BLES00001-SAVE"));
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime,
                                    MakeTar({{"DATA.BIN", "someone else's"}})});
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
}

TEST(SizesAndTimesReadAsAPersonReadsThem)
{
    CHECK_EQUAL(std::string("3787 KB"), ShownSize(3878400));
    CHECK_EQUAL(std::string("9999 KB"), ShownSize(9999 * 1024 + 1023));
    CHECK_EQUAL(std::string("36 MB"), ShownSize(38 * 1000 * 1000));
    // The console's own: day first, 12-hour clock, an hour east of UTC.
    const DateStyle console{DateOrder::DayMonthYear, true, 60};
    CHECK_EQUAL(std::string("14/11/2026  11:56 AM"),
                ShownTime("2026-11-14T10:56:21.672Z", console));
    CHECK_EQUAL(std::string("29/12/2023  6:19 PM"), ShownTime("2023-12-29T17:19:00.000Z", console));
    // Midnight and noon, and a date that local time moves to the next day, month and year.
    CHECK_EQUAL(std::string("1/1/2024  12:30 AM"), ShownTime("2023-12-31T23:30:00.000Z", console));
    CHECK_EQUAL(std::string("14/11/2026  12:05 PM"),
                ShownTime("2026-11-14T11:05:00.000Z", console));
    CHECK_EQUAL(
        std::string("2024/2/29  12:05"),
        ShownTime("2024-02-29T13:05:00.000Z", DateStyle{DateOrder::YearMonthDay, false, -60}));
    CHECK_EQUAL(
        std::string("12/31/2023  23:30"),
        ShownTime("2023-12-31T23:30:00.000Z", DateStyle{DateOrder::MonthDayYear, false, 0}));
    // A time not in Drive's form, or out of range, is shown as it is.
    CHECK_EQUAL(std::string("soon"), ShownTime("soon", console));
    CHECK_EQUAL(std::string("2026-13-45T99:99"), ShownTime("2026-13-45T99:99", console));
}

namespace
{
const char kForeignSave[] = "BLES00005-SAVE";
const char kOtherSavedataForResign[] = "/dev_hdd0/home/00000003/savedata";
const char kUsbSavedataForResign[] = "/dev_usb001/PS3/SAVEDATA";

// Whether StoreForeignSave() damages a signature of the save's PARAM.PFD.
const bool kDamaged = true;
const bool kSound = false;

/**
 * Puts a save of another console's user in the cloud, signed with a disc hash key of its game's
 * own.
 * @param damaged kDamaged when a signature of its PARAM.PFD is not to hold, else kSound
 */
void StoreForeignSave(Setup &setup, bool damaged)
{
    const std::string sfo = MakeSfo("Game Five", TestOwner(1, 'a', "0123456789abcdef"));
    std::string pfd = MakePfd(sfo, std::string(kIdpsSize, '\x11'), std::string(16, '\x77'), 3);
    if (damaged)
    {
        pfd[0x7B60] ^= 1;
    }
    setup.cloud.Store(
        TestCloudItem{std::string(kForeignSave) + ".tar", setup.rootId, octetMime,
                      MakeTar({{paramSfoName, sfo}, {paramPfdName, pfd}, {"DATA.BIN", "five"}})});
}
} // namespace

TEST(SaveOfAnotherConsoleIsDownloadedAsThisUsersOwn)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kSound);
    setup.target = &kHere;
    setup.Run();
    const std::string folder = std::string(kSavedata) + "/" + kForeignSave;
    SaveOwner owner;
    CHECK(ReadSfoOwner(setup.console.Content(folder + "/PARAM.SFO"), owner) &&
          owner == kHere.owner);
    CHECK_EQUAL(std::string("five"), setup.console.Content(folder + "/DATA.BIN"));
    // Made this user's as it was downloaded, the save is not taken for a change of the user's.
    const int creates = setup.cloud.Creates();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(SaveThatCannotBeMadeThisUsersIsDownloadedAsItIsAndIsNamed)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kDamaged);
    SyncState state(setup.console.Scratch() + "/state.json",
                    setup.console.Scratch() + "/state.backup");
    state.Load();
    Sync sync(setup.cloud, state, setup.console, setup.registry, setup.display, setup.clock,
              setup.rootId, kSavedata, kOwnSave, setup.console.Scratch(), &kHere);
    CHECK(sync.Run());
    CHECK(sync.NotResigned() == std::vector<std::string>{kForeignSave});
    SaveOwner owner;
    CHECK(ReadSfoOwner(
              setup.console.Content(std::string(kSavedata) + "/" + kForeignSave + "/PARAM.SFO"),
              owner) &&
          owner.userId == 1);
}

TEST(SaveCopiedToTheUserIsMadeThatUsers)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kSound);
    setup.target = &kHere;
    {
        Browsing browsing(setup, setup.console);
        CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry,
                                                            false}) == Copied::Done);
    }
    SaveOwner owner;
    CHECK(ReadSfoOwner(
              setup.console.Content(std::string(kSavedata) + "/" + kForeignSave + "/PARAM.SFO"),
              owner) &&
          owner == kHere.owner);
}

TEST(SaveThatCannotBeMadeTheUsersIsNotCopiedToAUserButToAUsbDevice)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    setup.console.MakeDirectories(kOtherSavedataForResign);
    setup.console.MakeDirectories(kUsbSavedataForResign);
    StoreForeignSave(setup, kDamaged);
    setup.target = &kHere;
    Browsing browsing(setup, setup.console);
    // Neither to this user nor to another: the game might refuse a save left someone else's.
    CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry,
                                                        false}) == Copied::NotAllowed);
    CHECK(browsing.browser.Copy(
              kForeignSave, CopyPlace{kOtherSavedataForResign, &kHere, &setup.registry, false}) ==
          Copied::NotAllowed);
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/" + kForeignSave));
    CHECK(!setup.console.Exists(std::string(kOtherSavedataForResign) + "/" + kForeignSave));
    CHECK(browsing.state.Find(kForeignSave) == nullptr);
    CHECK(setup.registry.folders.empty());
    // A USB device keeps saves as they are.
    CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kUsbSavedataForResign, nullptr,
                                                        &setup.registry, true}) == Copied::Done);
}

TEST(SaveIsNotCopiedToAUserWhoseIdsCannotBeReadButSyncedAsItIs)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    setup.console.MakeDirectories(kOtherSavedataForResign);
    StoreForeignSave(setup, kSound);
    {
        Browsing browsing(setup, setup.console);
        CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kOtherSavedataForResign, nullptr,
                                                            &setup.registry, false}) ==
              Copied::NotAllowed);
        CHECK(!setup.console.Exists(std::string(kOtherSavedataForResign) + "/" + kForeignSave));
        // Nor to this user, whose own ids cannot be read either.
        CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry,
                                                            false}) == Copied::NotAllowed);
        CHECK(!setup.console.Exists(std::string(kSavedata) + "/" + kForeignSave));
        CHECK(browsing.state.Find(kForeignSave) == nullptr && setup.registry.folders.empty());
        // Refused before the download: nothing was fetched for it.
        CHECK_EQUAL(0, setup.cloud.Downloads());
    }
    // The sync still downloads it as it is.
    setup.Run();
    CHECK_EQUAL(std::string("five"),
                setup.console.Content(std::string(kSavedata) + "/" + kForeignSave + "/DATA.BIN"));
}

TEST(SaveSyncedAsItWasIsRegisteredToo)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kDamaged);
    setup.target = &kHere;
    setup.Run();
    CHECK(setup.registry.folders ==
          std::vector<std::string>{std::string(kSavedata) + "/" + kForeignSave});
}

TEST(BrowserDeletesFromTheCloudOnlyASaveTheConsoleHasNot)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.Remove("BLES00001-SAVE") == RemoveResult::OnConsole);
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    setup.DeleteSave("BLES00001-SAVE");
    CHECK(browsing.browser.Remove("BLES00001-SAVE") == RemoveResult::Removed);
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr);
    CHECK_EQUAL(std::string("BLUS00002-AUTO.tar\n"), setup.cloud.Tree(setup.rootId));
    CHECK_EQUAL(std::size_t(1), browsing.browser.Games().size());
    // Its base went with it, so the next sync has nothing to ask about it.
    setup.Run();
    CHECK(setup.display.questions.empty());
    CHECK(
        ShownResult("BLES00001-SAVE", RemoveResult::OnConsole).text.find("delete it there first") !=
        std::string::npos);
}

TEST(BrowserListsGamesByTrimmedNameAndSavesNewestFirst)
{
    Setup setup;
    setup.cloud.Store(TestCloudItem{"BLES00009-A.tar", setup.rootId, octetMime, MakeTar({})});
    setup.cloud.Store(TestCloudItem{"BLES00009-B.tar", setup.rootId, octetMime, MakeTar({})});
    setup.cloud.Store(TestCloudItem{"BLUS00008-SAVE.tar", setup.rootId, octetMime, MakeTar({})});
    // A byte order would put "  Zebra" before "apple"; a case-blind one by name puts it after.
    setup.cloud.SetDescription(setup.ArchiveId("BLES00009-A"), "  Zebra");
    setup.cloud.SetDescription(setup.ArchiveId("BLES00009-B"), "  Zebra");
    setup.cloud.SetDescription(setup.ArchiveId("BLUS00008-SAVE"), "apple");
    // The save that sorts last by name was stored last.
    setup.cloud.SetModified(setup.ArchiveId("BLES00009-A"), "2026-01-01T10:00:00.000Z");
    setup.cloud.SetModified(setup.ArchiveId("BLES00009-B"), "2026-02-01T10:00:00.000Z");
    setup.console.MakeDirectories(kSavedata);
    Browsing browsing(setup, setup.console);
    const std::vector<CloudGame> games = browsing.browser.Games();
    CHECK_EQUAL(std::size_t(2), games.size());
    if (games.size() == 2)
    {
        CHECK_EQUAL(std::string("apple (BLUS00008)"), games[0].label);
        CHECK_EQUAL(std::string("Zebra"), games[1].name);
        CHECK(games[1].saves == (std::vector<std::string>{"BLES00009-B", "BLES00009-A"}));
    }
}

namespace
{
const char kUsbSaves[] = "/dev_usb000/PS3/SAVEDATA";
const char kSecondUsbSaves[] = "/dev_usb001/PS3/SAVEDATA";

/** Imports the saves a console's USB drive holds, as the menu does. */
ImportResult Import(Setup &setup, TestConsole &on)
{
    SyncState state(on.Scratch() + "/state.json", on.Scratch() + "/state.backup");
    state.Load();
    SaveImport import(setup.cloud, state, on, setup.display, setup.clock, setup.rootId, kOwnSave,
                      on.Scratch());
    ImportResult result{0, 0, 0, 0};
    CHECK(import.Run({kUsbSaves, kSecondUsbSaves}, result));
    return result;
}

/** Puts a save, a PARAM.SFO and a data file, in a drive's save folder. */
void PutUsbSave(TestConsole &console, const char *folder, const std::string &name,
                const std::string &data)
{
    const std::string save = std::string(folder) + "/" + name;
    console.Put(save + "/PARAM.SFO", MakeSfo("Game"), kWritten);
    console.Put(save + "/DATA.BIN", data, kWritten);
}
} // namespace

TEST(UsbSavesAreUploadedKeptInTheCloudOnly)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    // A copy of a save the cloud has already, and one it has not.
    PutUsbSave(setup.console, kUsbSaves, "BLES00001-SAVE", "old copy");
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    // What a computer leaves on a drive is not a save.
    setup.console.Put(std::string(kUsbSaves) + "/.DS_Store", "finder", kWritten);
    setup.console.MakeDirectories(std::string(kUsbSaves) + "/EMPTY");
    const ImportResult result = Import(setup, setup.console);
    CHECK_EQUAL(std::size_t(1), result.imported);
    CHECK_EQUAL(std::size_t(1), result.skipped);
    CHECK_EQUAL(std::size_t(0), result.failed);
    CHECK_EQUAL(std::string("data-1"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK(setup.cloud.CloudOnly(setup.ArchiveId("NPEB00003-USB")));
    CHECK_EQUAL(CloudTime(kWritten), setup.cloud.Modified(setup.ArchiveId("NPEB00003-USB")));
    // A second import finds it all there.
    CHECK_EQUAL(std::size_t(2), Import(setup, setup.console).skipped);
}

TEST(UsbImportLeavesTheSavesTheCloudHasUnread)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    PutUsbSave(setup.console, kUsbSaves, "BLES00001-SAVE", "old copy");
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    const ImportResult result = Import(setup, setup.console);
    CHECK_EQUAL(std::size_t(1), result.skipped);
    CHECK_EQUAL(std::size_t(1), result.imported);
    // Reading a save is listing its folder: the one the cloud has is not read.
    CHECK(!setup.console.WasListed(std::string(kUsbSaves) + "/BLES00001-SAVE"));
    CHECK(setup.console.WasListed(std::string(kUsbSaves) + "/NPEB00003-USB"));
}

TEST(SaveKeptInTheCloudOnlyIsDownloadedOnlyWhenPicked)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    Import(setup, setup.console);
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK(!other.Exists(std::string(kSavedata) + "/NPEB00003-USB"));
    CHECK(setup.display.questions.empty());
    {
        setup.target = &kHere;
        Browsing browsing(setup, other);
        CHECK(browsing.browser.Copy("NPEB00003-USB", CopyPlace{kSavedata, nullptr, &setup.registry,
                                                               false}) == Copied::Done);
    }
    CHECK_EQUAL(std::string("usb"),
                other.Content(std::string(kSavedata) + "/NPEB00003-USB/DATA.BIN"));
    // Played on and uploaded, it is an ordinary save again.
    other.Put(std::string(kSavedata) + "/NPEB00003-USB/DATA.BIN", "played on", kChanged);
    setup.Run(other, kSavedata);
    CHECK(!setup.cloud.CloudOnly(setup.ArchiveId("NPEB00003-USB")));
}

TEST(SaveOnTwoUsbDrivesIsUploadedOnceAndAnUnreadableOneIsCounted)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    PutUsbSave(setup.console, kUsbSaves, "NPEB00004-BOTH", "first");
    PutUsbSave(setup.console, kSecondUsbSaves, "NPEB00004-BOTH", "second");
    // A file name too long for an archive, so the save cannot be uploaded.
    PutUsbSave(setup.console, kSecondUsbSaves, "NPEB00005-BAD", "bad");
    setup.console.Put(std::string(kSecondUsbSaves) + "/NPEB00005-BAD/" + std::string(120, 'x'),
                      "bad", kWritten);
    const ImportResult result = Import(setup, setup.console);
    CHECK_EQUAL(std::size_t(1), result.imported);
    CHECK_EQUAL(std::size_t(1), result.duplicates);
    CHECK_EQUAL(std::size_t(1), result.failed);
    CHECK_EQUAL(std::string("first"), setup.Archive("NPEB00004-BOTH")[0].content);
}

TEST(SaveKeptInTheCloudOnlyThatTheConsoleHasTooIsTakenAsTheSame)
{
    Setup setup;
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    Import(setup, setup.console);
    // The console has the same save, without a base: the archive tells they are one.
    PutUsbSave(setup.console, kSavedata, "NPEB00003-USB", "usb");
    setup.Run();
    CHECK(setup.display.questions.empty());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

namespace
{
const char kUsbDevice[] = "/dev_usb000";
const char kUsbSavedata[] = "/dev_usb000/PS3/SAVEDATA";
const char kOtherSavedata[] = "/dev_hdd0/home/00000002/savedata";
const char kCopying[] = "Copying...\nPlease wait.";
const char kDeleting[] = "Deleting...\nPlease wait.";
const char kNotAllowed[] = "Copying of this saved data is not allowed.";
const char kSameName[] =
    "The data cannot be saved. There is saved data with the same name at the save destination.";

/**
 * A copy's or a delete's display that keeps what it was told, and stops as a script says: the user
 * asks to stop while the bar is at a given step, and answers the question from the script.
 */
class ScriptedBarDisplay : public BarDisplay
{
  public:
    void OpenBar(const std::string &message) override
    {
        messages.push_back(message);
        filled = 0;
    }
    void AdvanceBar(unsigned int points) override
    {
        filled += points;
        ++steps;
        stopAsked = stopAsked || steps == stopAtStep;
    }
    bool Cancelled() const override
    {
        return stopAsked;
    }
    void Resume() override
    {
        stopAsked = false;
        ++resumed;
    }
    Answer AskToStop(const std::string &question) override
    {
        questions.push_back(question);
        return answer;
    }
    void ShowBarError(const std::string &message) override
    {
        errors.push_back(message);
    }
    void Close() override
    {
        closed = true;
    }

    /** The bar's step after which the user asks to stop; 0 for never. */
    unsigned int stopAtStep = 0;
    Answer answer = Answer::None;
    std::vector<std::string> messages;
    std::vector<std::string> questions;
    std::vector<std::string> errors;
    unsigned int filled = 0;
    unsigned int steps = 0;
    unsigned int resumed = 0;
    bool stopAsked = false;
    bool closed = false;
};

/** A batch read from the action file; its action is Delete and its list empty when refused. */
XmbBatch Batch(const std::string &action)
{
    XmbBatch batch{XmbBatchAction::Delete, std::string(), {}, {}};
    ReadXmbBatch(action, batch);
    return batch;
}

/** Whether a save folder is there with a file of a content. */
bool HasCopy(TestConsole &console, const std::string &savedata, const std::string &save,
             const std::string &content)
{
    return console.Content(savedata + "/" + save + "/DATA.BIN") == content;
}

const std::vector<std::string> kBothSaves{"BLES00001-SAVE", "BLUS00002-AUTO"};
} // namespace

TEST(XmbBatchesAreReadFromTheActionFileAndAnythingElseIsRefused)
{
    XmbBatch batch = Batch("copy:user:00000002\nBLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::CopyToUser && batch.destination == "00000002");
    CHECK(batch.names == kBothSaves);
    batch = Batch("copy:usb:000\nBLES00001-SAVE");
    CHECK(batch.action == XmbBatchAction::CopyToUsb && batch.destination == "000");
    batch = Batch("delete\nBLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::Delete && batch.names == kBothSaves);
    batch = Batch("upload\nBLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::Upload && batch.destination.empty() &&
          batch.names == kBothSaves && batch.overwrites.empty());
    // A save the user chose to replace in the cloud is marked so; its name is the save's.
    batch = Batch("upload\n+BLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.names == kBothSaves &&
          batch.overwrites == std::vector<std::string>{"BLES00001-SAVE"});
    const char *refused[] = {
        // An upload names its saves alone, of the same names as the others.
        "upload", "upload:\nA", "upload:usb:000\nA", "upload\n../A", "upload\nA\nA",
        "upload\nA\n+A", "upload\n+", "upload\n++A", "upload\n+../A",
        // Only an upload replaces a save of the same name.
        "delete\n+A", "copy:user:00000002\n+A", "copy:usb:000\n+A",
        // No save, or a first line of another form.
        "delete", "copy:user:00000002", "copy:user:0000002\nA", "copy:user:000000002\nA",
        "copy:user:0000000x\nA", "copy:usb:00\nA", "copy:usb:0001\nA", "move\nA",
        "delete:BLES00001-SAVE", "deleteall:BLES00001", "deleteall\nA", "copy:\nA",
        // A name with a path in it, an empty one, one of other characters, or one twice.
        "delete\n../BLES00001-SAVE", "delete\nBLES00001/SAVE", "delete\nA\n\nB", "delete\nA\r",
        "delete\nA B", "delete\nA\nA"};
    for (const char *action : refused)
    {
        if (ReadXmbBatch(action, batch))
        {
            ReportFailure(__FILE__, __LINE__, std::string("read: ") + action);
        }
    }
    // As the console names a save folder: at most 31 characters, capitals, digits, - and _.
    CHECK(ReadXmbBatch("delete\n" + std::string(31, 'A'), batch));
    CHECK(!ReadXmbBatch("delete\n" + std::string(32, 'A'), batch));
    CHECK(!ReadXmbBatch("delete\nbles00001-save", batch));
    // One save's delete is a batch of one, as its Delete and its game folder's write it.
    batch = Batch("delete\nBLES00001-SAVE");
    CHECK(batch.action == XmbBatchAction::Delete &&
          batch.names == std::vector<std::string>{"BLES00001-SAVE"});
}

TEST(XmbCopyGoesWhereTheUserOrTheUsbDeviceIs)
{
    TestConsole console;
    CHECK(MakeCopySavedata(console, Batch("copy:user:00000002\nA")).empty());
    CHECK(MakeCopySavedata(console, Batch("copy:usb:000\nA")).empty());
    CHECK(MakeCopySavedata(console, Batch("delete\nA")).empty());
    console.MakeDirectories("/dev_hdd0/home/00000002");
    console.MakeDirectories(kUsbDevice);
    CHECK_EQUAL(std::string(kOtherSavedata),
                MakeCopySavedata(console, Batch("copy:user:00000002\nA")));
    CHECK(console.Exists(kOtherSavedata));
    // The system makes PS3/SAVEDATA on a USB device it copies to.
    CHECK_EQUAL(std::string(kUsbSavedata), MakeCopySavedata(console, Batch("copy:usb:000\nA")));
    CHECK(console.Exists(kUsbSavedata));
}

TEST(XmbCopyToUsbTakesTheSavesAsTheyAreWithOneBar)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.MakeDirectories(kUsbSavedata);
    // A target would make another user's copy theirs; a USB device's place has none.
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool copied = false;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kUsbSavedata, nullptr, &setup.registry, true}, display, &copied);
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    CHECK(copied && !notice.problem);
    CHECK(display.messages == std::vector<std::string>{kCopying});
    CHECK_EQUAL(100u, display.filled);
    CHECK(display.closed && display.errors.empty() && display.questions.empty());
    CHECK(HasCopy(setup.console, kUsbSavedata, "BLES00001-SAVE", "data-1"));
    CHECK(HasCopy(setup.console, kUsbSavedata, "BLUS00002-AUTO", "data-2"));
    CHECK_EQUAL(setup.console.Content(std::string(kSave) + "/PARAM.SFO"),
                setup.console.Content(std::string(kUsbSavedata) + "/BLES00001-SAVE/PARAM.SFO"));
    // The copies are no part of the user's sync.
    CHECK(setup.Run());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(XmbCopyToAnotherUserMakesTheSavesThatUsersWithoutABaseOfTheirs)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const Notice notice =
        CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"},
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display);
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    SaveOwner owner;
    CHECK(ReadSfoOwner(other.Content(std::string(kOtherSavedata) + "/BLES00001-SAVE/PARAM.SFO"),
                       owner) &&
          owner == kHere.owner);
    CHECK(setup.registry.folders ==
          std::vector<std::string>{std::string(kOtherSavedata) + "/BLES00001-SAVE"});
    // This user's bases are this user's saves'.
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr);
    CHECK(!other.Exists(std::string(kSavedata) + "/BLES00001-SAVE"));
}

TEST(XmbCopyToAUserWhoseIdsCannotBeReadRefusesEachSaveUnfetchedAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int fetchedBefore = setup.cloud.Downloads();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kOtherSavedata, nullptr, &setup.registry, false}, display, &copied);
    // Each save told, the next one tried all the same, as for any refusal.
    CHECK_EQUAL(2u, display.errors.size());
    CHECK(display.errors[0].find(kNotAllowed) != std::string::npos &&
          display.errors[1].find(kNotAllowed) != std::string::npos);
    CHECK(display.filled == 100 && !copied && notice.text.empty());
    CHECK_EQUAL(fetchedBefore, setup.cloud.Downloads());
    CHECK(!other.Exists(std::string(kOtherSavedata) + "/BLES00001-SAVE"));
}

TEST(XmbCopyToThisUserIsADownloadWithItsBase)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    bool copied = false;
    CopyXmbSaves(browsing.browser, {"BLUS00002-AUTO"},
                 CopyPlace{kSavedata, nullptr, &setup.registry, false}, display, &copied);
    CHECK(copied && HasCopy(other, kSavedata, "BLUS00002-AUTO", "data-2"));
    const SaveBase *base = browsing.state.Find("BLUS00002-AUTO");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLUS00002-AUTO") &&
          !base->downloading);
    CHECK(browsing.browser.Status("BLUS00002-AUTO") == SaveStatus::Same);
}

TEST(XmbCopyToThisUserThatFailsHalfwayLeavesNothingAndCanBeDoneAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    const std::string folder = std::string(kSavedata) + "/BLES00001-SAVE";
    const CopyPlace here{kSavedata, nullptr, &setup.registry, false};
    // The disk fails after the first file of the save.
    other.FailWritesIn(folder, 1);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", here) == Copied::Failed);
    CHECK(!other.Exists(folder));
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr && setup.registry.folders.empty());
    // Nothing of it refuses the next copy.
    other.FailWritesIn(std::string(), 0);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", here) == Copied::Done);
    CHECK(HasCopy(other, kSavedata, "BLES00001-SAVE", "data-1"));
}

TEST(XmbCopyRefusesASaveTheDestinationHasAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    // User 2 has a save of the first name already; the copy never replaces it.
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display);
    CHECK(display.errors ==
          std::vector<std::string>{std::string("Game One (BLES00001):\nBLES00001-SAVE\n\n") +
                                   kSameName});
    CHECK_EQUAL(std::string("other user"),
                setup.console.Content(std::string(kOtherSavedata) + "/BLES00001-SAVE/DATA.BIN"));
    CHECK(HasCopy(setup.console, kOtherSavedata, "BLUS00002-AUTO", "data-2"));
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    CHECK_EQUAL(100u, display.filled);
}

TEST(XmbCopyWhoseEverySaveIsRefusedEndsWithNothingMoreSaid)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice =
        CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"},
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display, &copied);
    // User 2 has the save already: refused, not failed.
    CHECK(display.errors.size() == 1 && display.errors[0].find(kSameName) != std::string::npos);
    CHECK(notice.text.empty() && !copied && display.closed);
}

TEST(XmbCopyRefusesACopyProtectedSaveElsewhereButNotToThisUser)
{
    Setup setup;
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/PARAM.SFO",
                      MakeSfo(SaveTexts{"Locked", std::string(), std::string()}, owner, 1),
                      kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/DATA.BIN", "locked", kWritten);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    other.MakeDirectories(kUsbSavedata);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    CopyXmbSaves(browsing.browser, {"BLES00003-LOCKED"},
                 CopyPlace{kUsbSavedata, nullptr, &setup.registry, true}, display);
    CHECK(display.errors.size() == 1 && display.errors[0].find(kNotAllowed) != std::string::npos);
    CHECK(!other.Exists(std::string(kUsbSavedata) + "/BLES00003-LOCKED"));
    CHECK(setup.registry.folders.empty());
    // The user's own backup comes back to the user as the sync would bring it.
    setup.target = &kHere;
    Browsing own(setup, other);
    bool copied = false;
    CopyXmbSaves(own.browser, {"BLES00003-LOCKED"},
                 CopyPlace{kSavedata, nullptr, &setup.registry, false}, display, &copied);
    CHECK(copied && HasCopy(other, kSavedata, "BLES00003-LOCKED", "locked"));
}

TEST(XmbCopyStopsWhenTheUsbDeviceIsFull)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kUsbSavedata);
    other.SetFreeBytes(4);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kUsbSavedata, nullptr, &setup.registry, true}, display, &copied);
    CHECK(display.errors ==
          std::vector<std::string>{"There is not enough free space on the USB device."});
    CHECK(notice.text.empty() && !copied && display.closed);
    CHECK(other.List(kUsbSavedata).empty());
    // With room for both, both go.
    other.SetFreeBytes(1024 * 1024);
    CHECK_EQUAL(std::string("Copy completed."),
                CopyXmbSaves(browsing.browser, kBothSaves,
                             CopyPlace{kUsbSavedata, nullptr, &setup.registry, true}, display)
                    .text);
}

TEST(XmbCopyStopsAtAnErrorAndLeavesNoSaveBehind)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    setup.cloud.DamageDownloads(true);
    ScriptedBarDisplay display;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(notice.text.empty());
    CHECK(other.List(kOtherSavedata).empty());
    CHECK_EQUAL(0u, display.steps);
    // A save that cannot be written once downloaded is not registered, nor left half there.
    setup.cloud.DamageDownloads(false);
    const std::string gone = "/dev_hdd0/home/00000003/savedata";
    ScriptedBarDisplay unwritable;
    CopyXmbSaves(browsing.browser, kBothSaves, CopyPlace{gone, &kHere, &setup.registry, false},
                 unwritable);
    CHECK(unwritable.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(setup.registry.folders.empty());
    CHECK(!other.Exists(gone + "/BLES00001-SAVE"));
    // A place that is not there is an error too, before anything is downloaded.
    ScriptedBarDisplay nowhere;
    CopyXmbSaves(browsing.browser, kBothSaves,
                 CopyPlace{std::string(), nullptr, &setup.registry, false}, nowhere);
    CHECK(nowhere.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
}

TEST(XmbCopyAsksBeforeItStopsAndGoesOnOnNo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kUsbSavedata);
    Browsing browsing(setup, other);
    ScriptedBarDisplay goOn;
    goOn.stopAtStep = 1;
    goOn.answer = Answer::No;
    CHECK_EQUAL(std::string("Copy completed."),
                CopyXmbSaves(browsing.browser, kBothSaves,
                             CopyPlace{kUsbSavedata, nullptr, &setup.registry, true}, goOn)
                    .text);
    CHECK(goOn.questions == std::vector<std::string>{"Do you want to cancel the copy operation?"});
    CHECK(goOn.resumed == 1 && goOn.filled == 100);
    CHECK(HasCopy(other, kUsbSavedata, "BLUS00002-AUTO", "data-2"));

    TestConsole stopped;
    stopped.MakeDirectories(kUsbSavedata);
    Browsing there(setup, stopped);
    ScriptedBarDisplay stop;
    stop.stopAtStep = 1;
    stop.answer = Answer::Yes;
    const Notice notice = CopyXmbSaves(
        there.browser, kBothSaves, CopyPlace{kUsbSavedata, nullptr, &setup.registry, true}, stop);
    // The save copied before the question stays; the rest is not copied, and nothing more said.
    CHECK(notice.text.empty() && stop.closed && stop.questions.size() == 1);
    CHECK(HasCopy(stopped, kUsbSavedata, "BLES00001-SAVE", "data-1"));
    CHECK(!stopped.Exists(std::string(kUsbSavedata) + "/BLUS00002-AUTO"));
}

TEST(XmbUploadCopiesTheUsersSavesToTheCloudWithBasesTheNextSyncKeeps)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice = UploadXmbSaves(browsing.browser, kBothSaves, {}, display, &uploaded);
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    CHECK(uploaded && display.closed && display.filled == 100 && display.errors.empty());
    CHECK(display.messages == std::vector<std::string>{kCopying});
    for (const std::string &name : kBothSaves)
    {
        const SaveBase *base = browsing.state.Find(name);
        CHECK(base != nullptr && !setup.ArchiveId(name).empty() &&
              base->fileId == setup.ArchiveId(name));
    }
    // The user's own saves, not kept in the cloud only: every console's sync takes them.
    CHECK(!setup.cloud.CloudOnly(setup.ArchiveId("BLES00001-SAVE")));
    // The next sync finds each save as its base: nothing to move, nothing to ask.
    const int creates = setup.cloud.Creates();
    const int updates = setup.cloud.Updates();
    const int downloads = setup.cloud.Downloads();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(updates, setup.cloud.Updates());
    CHECK_EQUAL(downloads, setup.cloud.Downloads());
    CHECK(setup.display.questions.empty());
}

TEST(XmbUploadReplacesTheCloudsSaveOfTheSameName)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    // Played on, as the user then copies it to the cloud from the XMB rather than syncing.
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    CHECK_EQUAL(
        std::string("Copy completed."),
        UploadXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, display).text);
    CHECK_EQUAL(id, setup.ArchiveId("BLES00001-SAVE"));
    bool played = false;
    for (const TarFile &file : setup.Archive("BLES00001-SAVE"))
    {
        played = played || (file.name == "DATA.BIN" && file.content == "played on");
    }
    CHECK(played);
    const int updates = setup.cloud.Updates();
    setup.Run();
    CHECK_EQUAL(updates, setup.cloud.Updates());
    CHECK(setup.display.questions.empty());
}

TEST(XmbUploadRefusesACopyProtectedSaveAndGoesOn)
{
    Setup setup;
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/PARAM.SFO",
                      MakeSfo(SaveTexts{"Locked", std::string(), std::string()}, owner, 1),
                      kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLUS00002-AUTO/DATA.BIN", "data-2", kWritten);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice = UploadXmbSaves(browsing.browser, {"BLES00003-LOCKED", "BLUS00002-AUTO"},
                                         {}, display, &uploaded);
    CHECK(display.errors.size() == 1 && display.errors[0].find(kNotAllowed) != std::string::npos &&
          display.errors[0].find("Locked") != std::string::npos);
    CHECK(setup.ArchiveId("BLES00003-LOCKED").empty());
    CHECK(!setup.ArchiveId("BLUS00002-AUTO").empty());
    CHECK(uploaded && notice.text == "Copy completed." && display.filled == 100);
    // Every save refused: nothing more said, as a copy whose every save was refused.
    ScriptedBarDisplay refused;
    CHECK(UploadXmbSaves(browsing.browser, {"BLES00003-LOCKED"}, {}, refused).text.empty());
}

TEST(XmbUploadRefusesASaveTheCloudGotAfterTheListsAndTheUserDidNotChooseToReplace)
{
    Setup setup;
    PutSaves(setup.console);
    // The XMB's lists were written before the cloud got this save, so its page asked nothing.
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    const std::string archive = setup.cloud.Items().at(id).content;
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    setup.console.Put(std::string(kSavedata) + "/BLES00004-NEW/DATA.BIN", "new", kWritten);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice = UploadXmbSaves(browsing.browser, {"BLES00001-SAVE", "BLES00004-NEW"}, {},
                                         display, &uploaded);
    // Refused with the system's same-name text; the rest of the batch goes on.
    CHECK(display.errors.size() == 1 && display.errors[0].find(kSameName) != std::string::npos);
    CHECK_EQUAL(id, setup.ArchiveId("BLES00001-SAVE"));
    CHECK(setup.cloud.Items().at(id).content == archive);
    CHECK(!setup.ArchiveId("BLES00004-NEW").empty());
    CHECK(uploaded && notice.text == "Copy completed." && display.filled == 100);
}

TEST(XmbUploadNeverCopiesTheAppsOwnSave)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.Upload(kOwnSave) == Uploaded::NotAllowed);
    ScriptedBarDisplay display;
    bool uploaded = true;
    CHECK(UploadXmbSaves(browsing.browser, {kOwnSave}, {}, display, &uploaded).text.empty());
    CHECK(!uploaded && display.errors.size() == 1 &&
          display.errors[0].find(kNotAllowed) != std::string::npos);
    CHECK(setup.ArchiveId(kOwnSave).empty());
}

TEST(XmbUploadStopsAtASaveTheConsoleNoLongerHas)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = true;
    const Notice notice = UploadXmbSaves(browsing.browser, {"BLES00009-GONE", "BLUS00002-AUTO"}, {},
                                         display, &uploaded);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(notice.text.empty() && !uploaded && display.closed && display.steps == 0);
    CHECK(setup.ArchiveId("BLUS00002-AUTO").empty());
}

TEST(XmbUploadAsksBeforeItStopsAndKeepsWhatWent)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay stop;
    stop.stopAtStep = 1;
    stop.answer = Answer::Yes;
    bool uploaded = false;
    const Notice notice = UploadXmbSaves(browsing.browser, kBothSaves, {}, stop, &uploaded);
    CHECK(notice.text.empty() && stop.closed &&
          stop.questions == std::vector<std::string>{"Do you want to cancel the copy operation?"});
    CHECK(uploaded && !setup.ArchiveId(kBothSaves[0]).empty() &&
          setup.ArchiveId(kBothSaves[1]).empty());
}

TEST(XmbDeleteOfSeveralTrashesEachTheConsoleLacksAndAsksNothing)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    {
        // One on the console is kept, as the next sync would upload it again.
        setup.DeleteSave("BLUS00002-AUTO");
        Browsing here(setup, setup.console);
        bool changed = false;
        ScriptedBarDisplay display;
        const Notice mixed = DeleteXmbSaves(here.browser, kBothSaves, display, &changed);
        CHECK(changed);
        // Under the system's words and a bar, as the Saved Data Utility deletes several.
        CHECK(display.messages == std::vector<std::string>{kDeleting});
        CHECK(display.filled == 100 && display.closed && display.questions.empty());
        CHECK(display.errors.empty());
        // Not every save went, so the system's words would not be true: only the kept one is told.
        CHECK_EQUAL(std::string("BLES00001-SAVE is on this PS3; delete it there first, or the "
                                "next sync uploads it again."),
                    mixed.text);
        CHECK(mixed.system.empty() && !mixed.problem);
    }
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    bool changed = false;
    ScriptedBarDisplay display;
    const Notice gone = DeleteXmbSaves(there.browser, {"BLES00001-SAVE"}, display, &changed);
    CHECK(changed && !gone.problem);
    // Every save went: only the system's "Delete completed.", as the Saved Data Utility ends one.
    CHECK_EQUAL(std::string("Delete completed."), gone.text);
    CHECK_EQUAL(std::string("{explore_plugin:msg_deleted}"), NotificationLine(gone));
    CHECK(setup.display.questions.empty());
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLUS00002-AUTO").empty());
}

TEST(XmbDeleteOfSeveralStopsAtTheFirstErrorWithTheSystemsError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    const std::vector<std::string> three{"BLES00001-SAVE", "BLUS00002-AUTO", "BLES00001-SAVE2"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    {
        Browsing there(setup, other);
        // The second trash gets no answer.
        setup.cloud.FailTrashesAfter(1);
        ScriptedBarDisplay display;
        bool changed = false;
        const Notice notice = DeleteXmbSaves(there.browser, three, display, &changed);
        CHECK(display.errors ==
              std::vector<std::string>{"An error occurred during the delete operation."});
        // The save before the error stays gone, the one after it is not touched; nothing more
        // is said.
        CHECK(changed && display.closed && notice.text.empty() && notice.system.empty());
        CHECK(setup.ArchiveId("BLES00001-SAVE").empty());
        CHECK(!setup.ArchiveId("BLES00001-SAVE2").empty());
        CHECK_EQUAL(1u, display.steps);
    }
}

TEST(XmbDeleteOfAGameFolderKeepsWhatTheConsoleHasAndStopsAtAnError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::vector<std::string> game{"BLES00001-SAVE", "BLES00001-SAVE2"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    {
        // The game folder's Delete is a delete of its saves: the one this PS3 has is kept and told.
        Browsing here(setup, setup.console);
        ScriptedBarDisplay display;
        bool changed = false;
        const Notice notice = DeleteXmbSaves(here.browser, game, display, &changed);
        CHECK(changed && display.errors.empty() && display.filled == 100);
        CHECK(notice.text.find("BLES00001-SAVE is on this PS3") == 0);
        CHECK(!setup.ArchiveId("BLES00001-SAVE").empty());
        CHECK(setup.ArchiveId("BLES00001-SAVE2").empty());
    }
    // A trash that fails is the system's error, not a count that leaves it out.
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    setup.cloud.FailTrashesAfter(0);
    ScriptedBarDisplay display;
    const Notice notice = DeleteXmbSaves(there.browser, {"BLES00001-SAVE"}, display);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the delete operation."});
    CHECK(notice.text.empty() && display.closed);
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty());
}

TEST(XmbDeleteOfSeveralKeepsASaveTheConsoleHasAndStillStopsAtAnError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::vector<std::string> three{"BLES00001-SAVE", "BLES00001-SAVE2", "BLES00001-SAVE3"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE3.tar", setup.rootId, octetMime, MakeTar({})});
    Browsing here(setup, setup.console);
    // The first trash, the second save's, gets no answer.
    setup.cloud.FailTrashesAfter(0);
    ScriptedBarDisplay display;
    const Notice notice = DeleteXmbSaves(here.browser, three, display);
    // The save the console has is kept and passed as in a delete that ends well; after the error
    // nothing more is said, as the system ends one.
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the delete operation."});
    CHECK(notice.text.empty() && display.closed);
    CHECK_EQUAL(1u, display.steps);
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty() &&
          !setup.ArchiveId("BLES00001-SAVE3").empty());
}

TEST(DriveTrashAnswerNotFoundIsAFileOutOfTheCloudAndOnlyThere)
{
    CHECK(TrashLeftFileOut(200) && TrashLeftFileOut(204));
    // Deleted for good since the app listed it: out of the cloud all the same.
    CHECK(TrashLeftFileOut(kHttpNotFound));
    CHECK(!TrashLeftFileOut(403) && !TrashLeftFileOut(500) && !TrashLeftFileOut(-1));
    // To any other request, not found is no success.
    CHECK(!HttpSucceeded(kHttpNotFound) && HttpSucceeded(200) && !HttpSucceeded(301));
}

TEST(XmbDeleteOfSeveralCountsASaveGoneFromTheCloudAsDeletedAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    const std::vector<std::string> three{"BLES00001-SAVE", "BLUS00002-AUTO", "BLES00001-SAVE2"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    // Gone since the XMB listed it, before the app listed the cloud.
    setup.cloud.Delete(setup.ArchiveId("BLUS00002-AUTO"));
    Browsing there(setup, other);
    ScriptedBarDisplay display;
    bool changed = false;
    const Notice notice = DeleteXmbSaves(there.browser, three, display, &changed);
    CHECK(display.errors.empty() && display.filled == 100 && display.closed);
    CHECK(changed);
    CHECK_EQUAL(std::string("Delete completed."), notice.text);
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLES00001-SAVE2").empty());

    // Deleted for good after the app listed it, which Drive answers "not found": deleted too.
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE3.tar", setup.rootId, octetMime, MakeTar({})});
    {
        Browsing listed(setup, other);
        setup.cloud.Delete(setup.ArchiveId("BLES00001-SAVE3"));
        ScriptedBarDisplay afterListing;
        const Notice deleted =
            DeleteXmbSaves(listed.browser, {"BLES00001-SAVE3"}, afterListing, &changed);
        CHECK(afterListing.errors.empty());
        CHECK_EQUAL(std::string("Delete completed."), deleted.text);
    }
    // Gone, but this PS3 has it: told as a save the console has, as the next sync uploads it.
    {
        Browsing here(setup, setup.console);
        ScriptedBarDisplay onConsole;
        bool keptChanged = false;
        const Notice kept =
            DeleteXmbSaves(here.browser, {"BLES00001-SAVE"}, onConsole, &keptChanged);
        CHECK(onConsole.errors.empty() && keptChanged);
        CHECK_EQUAL(std::string("BLES00001-SAVE is on this PS3; delete it there first, or the "
                                "next sync uploads it again."),
                    kept.text);
    }

    // Only gone ones: deleted all the same, and the lists are to show them gone.
    Browsing again(setup, other);
    ScriptedBarDisplay goneOnly;
    bool goneChanged = false;
    const Notice none = DeleteXmbSaves(again.browser, kBothSaves, goneOnly, &goneChanged);
    CHECK(goneOnly.errors.empty() && goneChanged);
    CHECK_EQUAL(std::string("Delete completed."), none.text);
}

TEST(XmbDeleteOfSeveralStopsOnTheBackButtonWithoutAQuestion)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    ScriptedBarDisplay stop;
    stop.stopAtStep = 1;
    bool changed = false;
    const Notice notice = DeleteXmbSaves(there.browser, kBothSaves, stop, &changed);
    // As the system's: the save gone before the stop stays gone, and nothing more is said.
    CHECK(changed && stop.closed && stop.questions.empty());
    CHECK(notice.text.empty() && notice.system.empty());
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && !setup.ArchiveId("BLUS00002-AUTO").empty());
}
