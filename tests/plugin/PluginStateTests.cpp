// SPDX-License-Identifier: GPL-3.0-or-later
// The plugins' state between their rounds and modules on the PC: heap addresses kept in files, the
// ended flows the launcher frees a round later, the menu's rows for a target, the numbers in their
// texts, and the row index's lines the plugins skip or refuse.
#include "../Check.h"
#include "ConsoleFiles.h"
#include "Stubs.h"

extern "C"
{
#include "batch_ended.h"
#include "focus_settle.h"
#include "heap_address.h"
#include "local_saves.h"
#include "menu_rows.h"
#include "menu_target.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "row_index.h"
#include "row_texts.h"
#include "save_batch.h"
#include "vsh_types.h"
}

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace
{
/** An address on the VSH's heap, as the console has them; nothing is read or written there. */
void *HeapAddress(std::uint32_t address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

/** The objects a round freed, by their addresses. */
std::vector<std::uint32_t> &Freed()
{
    static std::vector<std::uint32_t> freed;
    return freed;
}

void RecordFree(void *object)
{
    Freed().push_back(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(object)));
}

/** A launcher round, with the objects it freed. */
std::vector<std::uint32_t> Round()
{
    Freed().clear();
    batch_ended_round(64, RecordFree);
    return Freed();
}

/** A save's record of the row index, its fields as the app writes them. */
std::string Record(const std::string &kind, const std::string &name, const std::string &game)
{
    return kind + "\tk_" + name + "\t" + name + "\tGame\t01/11/2026  1 KB\tSub\t01/11/2026" +
           "\t1 KB\tDetail\t" + game + "\n";
}

/** The lower list's rows the menu offers for a record. */
int LowerRows(const std::string &record)
{
    if (!menu_target_write(MENU_PLACE_CLOUD, xmb_view{'d', 't'}, record.c_str()))
    {
        return -1;
    }
    menu_head head;
    return menu_target_peek(&head) ? menu_row_count(&head, MENU_LIST_LOWER) : -1;
}
} // namespace

TEST(HeapAddressIsKeptWithItsMarkAndTakenOnlyOnTheHeap)
{
    const ConsoleFiles files;
    const char path[] = "/dev_hdd0/tmp/address";
    CHECK(heap_address_write(path, HeapAddress(0x2abc0010)));
    CHECK_EQUAL(std::string("owns2abc0010"), files.Get(path));
    CHECK(heap_address_read(path, 16) == HeapAddress(0x2abc0010));
    // Not aligned, not on the heap, no room for the object's size, not marked, cut short.
    files.Put(path, "owns2abc0012");
    CHECK(heap_address_read(path, 16) == nullptr);
    files.Put(path, "owns10000000");
    CHECK(heap_address_read(path, 16) == nullptr);
    files.Put(path, "owns2ffffff0");
    CHECK(heap_address_read(path, 0x20) == nullptr);
    CHECK(heap_address_read(path, 8) == HeapAddress(0x2ffffff0));
    files.Put(path, "abcd2abc0010");
    CHECK(heap_address_read(path, 16) == nullptr);
    files.Put(path, "owns2abc00");
    CHECK(heap_address_read(path, 16) == nullptr);
    files.Put(path, "owns2abc001g");
    CHECK(heap_address_read(path, 16) == nullptr);
    CHECK(heap_address_read("/dev_hdd0/tmp/missing", 16) == nullptr);
    CHECK(heap_range_valid(0x20000000, 0x10) && !heap_range_valid(0x1ffffff0, 0x10) &&
          !heap_range_valid(0x2ffffff0, 0x10));
}

TEST(DecimalNumbersAreWrittenWholeOrNotAtAll)
{
    char text[8] = "ab";
    CHECK_EQUAL(std::size_t(5), owns_text_put_decimal(text, 2, sizeof text, 7, 3));
    CHECK_EQUAL(std::string("ab007"), std::string(text));
    // No room for the whole number with its NUL: the text stays as it was.
    CHECK_EQUAL(std::size_t(5), owns_text_put_decimal(text, 5, sizeof text, 1234, 0));
    CHECK_EQUAL(std::string("ab007"), std::string(text));
    CHECK_EQUAL(std::size_t(7), owns_text_put_decimal(text, 5, sizeof text, 12, 2));
    CHECK_EQUAL(std::string("ab00712"), std::string(text));
    // A number wider than its digits keeps all its digits.
    char wide[16] = "";
    CHECK_EQUAL(std::size_t(4), owns_text_put_decimal(wide, 0, sizeof wide, 1234, 3));
    CHECK_EQUAL(std::string("1234"), std::string(wide));
    CHECK_EQUAL(std::size_t(10), owns_text_put_decimal(wide, 0, sizeof wide, 4294967295u, 0));
}

TEST(EndedFlowIsFreedOnlyARoundAfterItsFileWasFirstSeen)
{
    const ConsoleFiles files;
    char path[BATCH_ENDED_PATH_BYTES];
    CHECK(batch_ended_path(BATCH_ENDED_STEM, HeapAddress(0x2abc0010), path, sizeof path) > 0);
    CHECK_EQUAL(std::string("/dev_hdd0/tmp/owns_batch_ended_2abc0010"), std::string(path));
    CHECK_EQUAL(std::size_t(0),
                batch_ended_path(BATCH_ENDED_STEM, HeapAddress(0x2abc0010), path, 20));
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0010)));
    CHECK(files.Has("/dev_hdd0/tmp/owns_batch_ended_2abc0010"));
    CHECK(!files.Has("/dev_hdd0/tmp/owns_batch_writing_2abc0010"));
    // The round that first sees it frees nothing; the next one does, once.
    CHECK(Round().empty());
    CHECK(files.Has("/dev_hdd0/tmp/owns_batch_seen_2abc0010"));
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0020)));
    CHECK(Round() == std::vector<std::uint32_t>{0x2abc0010});
    CHECK(Round() == std::vector<std::uint32_t>{0x2abc0020});
    CHECK(Round().empty());
    CHECK(!files.Has("/dev_hdd0/tmp/owns_batch_seen_2abc0010"));
    // One that does not read back as written is taken away a round after it was seen, unfreed.
    files.Put("/dev_hdd0/tmp/owns_batch_ended_2abc0030", "owns2abc00");
    CHECK(Round().empty());
    CHECK(files.Has("/dev_hdd0/tmp/owns_batch_seen_2abc0030"));
    CHECK(Round().empty());
    CHECK(!files.Has("/dev_hdd0/tmp/owns_batch_seen_2abc0030"));
    // One being written is no round's; the console's start takes every one away.
    files.Put("/dev_hdd0/tmp/owns_batch_writing_2abc0040", "owns2abc");
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0050)));
    CHECK(Round().empty());
    batch_ended_forget();
    CHECK(Round().empty());
    CHECK(!files.Has("/dev_hdd0/tmp/owns_batch_writing_2abc0040"));
    CHECK(!files.Has("/dev_hdd0/tmp/owns_batch_seen_2abc0050"));
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(CopyAndDeleteAreOfferedOnlyForANameASaveFolderCanHave)
{
    const ConsoleFiles files;
    CHECK_EQUAL(3, LowerRows(Record("S", "BLES00001-SAVE", "BLES00001")));
    CHECK_EQUAL(
        3, LowerRows(Record("S", std::string("BLES00001-") + std::string(21, 'A'), "BLES00001")));
    // Only Information for a save of the cloud no save folder can have.
    CHECK_EQUAL(1, LowerRows(Record("S", "BLES00001-lower", "BLES00001")));
    CHECK_EQUAL(
        1, LowerRows(Record("S", std::string("BLES00001-") + std::string(22, 'A'), "BLES00001")));
    CHECK_EQUAL(1, LowerRows(Record("S", "BLES00001\\\\X", "BLES00001")));
    CHECK_EQUAL(1, LowerRows(Record("S", std::string(200, 'A'), "AAAAAAAAA")));
    // A game's row by its ID.
    CHECK_EQUAL(3, LowerRows("G\tg\tBLES00001\tGame\tinfo\t1\n"));
    CHECK_EQUAL(1, LowerRows("G\tg\t../SYS\tGame\tinfo\t1\n"));
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(BatchesNeverTakeASaveNoSaveFolderCanHave)
{
    const ConsoleFiles files;
    files.Put(kRows, Record("S", "BLES00001-A", "BLES00001") +
                         Record("S", "BLES00001-lower", "BLES00001") +
                         Record("S", "BLES00001-B", "BLES00001"));
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 2 &&
          std::strcmp(game->saves[1].name, "BLES00001-B") == 0);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(save_batch_of_save("BLES00001-lower") == nullptr);
    files.Put(kRows, Record("S", "BLES00002-lower", "BLES00002"));
    CHECK(save_batch_of_game("BLES00002") == nullptr);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(RowIndexLineTooLongIsSkippedAndAnEmptyKindIsNoRecord)
{
    const ConsoleFiles files;
    const std::string tooLong = "S\tk\t" + std::string(5000, 'X') + "\n";
    files.Put(kRows, tooLong + Record("S", "BLES00001-A", "BLES00001") + "\t\t\t\n" + "\n" +
                         Record("", "BLES00001-C", "BLES00001") + tooLong +
                         Record("S", "BLES00001-B", "BLES00001"));
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 2);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    char *found = row_index_find("Game", "01/11/2026  1 KB", nullptr);
    // The two saves alike: no one row.
    CHECK(found == nullptr);
    files.Put(kRows, tooLong + "G\tg\tBLES00001\tOne\tOne info\t1\n");
    found = row_index_find("One", "One info", nullptr);
    CHECK(found != nullptr);
    if (found != nullptr)
    {
        vsh_delete(found);
    }
    // A view whose line is too long to read may hide a name its list shows: refused.
    files.Put(kRows, Record("S", "BLES00001-A", "BLES00001"));
    files.Put(std::string(kLists) + "owns_select_d.xml",
              "<Pair key=\"Ps3SaveData:Common.fileName\"><String>BLES00001-A</String></Pair>\n" +
                  std::string(5000, ' ') + "\n");
    CHECK(save_batch_of_view("owns_select_d") == nullptr);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(FocusedSavesTextsAreReadOnceUntilAnotherSaveIsFocused)
{
    const ConsoleFiles files;
    files.Put(kRows,
              Record("S", "BLES00001-A", "BLES00001") + Record("S", "BLES00001-B", "BLES00001"));
    row_texts *kept = nullptr;
    const auto reads = [](const std::function<void()> &focus)
    {
        const int before = stub_fs_opens();
        focus();
        return stub_fs_opens() - before;
    };
    const row_texts *texts = nullptr;
    CHECK_EQUAL(1, reads([&] { texts = row_texts_of(&kept, "BLES00001-A"); }));
    CHECK(texts != nullptr && std::string(texts->subtitle) == "Sub" &&
          std::string(texts->detail) == "Detail" && std::string(texts->name) == "BLES00001-A");
    // The focus back on the same row, as after the panel, a question or the chooser: no read.
    CHECK_EQUAL(0, reads([&] { texts = row_texts_of(&kept, "BLES00001-A"); }));
    CHECK_EQUAL(0, reads([&] { texts = row_texts_of(&kept, "BLES00001-A"); }));
    // Another row reads, and only its texts are kept.
    CHECK_EQUAL(1, reads([&] { texts = row_texts_of(&kept, "BLES00001-B"); }));
    CHECK(texts != nullptr && std::string(texts->name) == "BLES00001-B");
    CHECK_EQUAL(1, stub_heap_blocks());
    CHECK_EQUAL(1, reads([&] { texts = row_texts_of(&kept, "BLES00001-A"); }));
    // A save the index lacks: nothing shown, the kept texts stay.
    CHECK_EQUAL(1, reads([&] { texts = row_texts_of(&kept, "BLES00001-C"); }));
    CHECK(texts == nullptr && kept != nullptr && std::string(kept->name) == "BLES00001-A");
    row_texts_free(&kept);
    CHECK(kept == nullptr);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(SelectionViewOfAGameIsNamedOnlyForAnIdASaveFolderNameStartsWith)
{
    char view[SAVE_BATCH_VIEW_BYTES];
    CHECK_EQUAL(std::size_t(13), save_batch_view_id('d', nullptr, view, sizeof view));
    CHECK_EQUAL(std::string("owns_select_d"), std::string(view));
    const std::string longest(SAVE_FOLDER_NAME_MAX, 'A');
    CHECK_EQUAL(sizeof view - 1, save_batch_view_id('t', longest.c_str(), view, sizeof view));
    CHECK_EQUAL("owns_select_t_" + longest, std::string(view));
    // Its file and its list's address fit their buffers.
    char file[SAVE_BATCH_VIEW_FILE_BYTES];
    CHECK_EQUAL(sizeof file - 1, save_batch_view_file(view, file, sizeof file));
    // An ID no save folder name starts with, one too long, or no room: no view at all.
    CHECK_EQUAL(std::size_t(0), save_batch_view_id('t', "../SYS", view, sizeof view));
    CHECK_EQUAL(std::size_t(0),
                save_batch_view_id('t', (longest + "A").c_str(), view, sizeof view));
    CHECK_EQUAL(std::size_t(0), save_batch_view_id('t', "", view, sizeof view));
    CHECK_EQUAL(std::size_t(0), save_batch_view_id('t', "BLES00001", view, 20));
}

TEST(TheSavesInTheCloudRowOffersInformationAlone)
{
    const ConsoleFiles files;
    const std::string cloud = "C\towns_cloud\t\t\t11.8 GB / 15 GB\n";
    menu_head head;
    CHECK(menu_target_write(MENU_PLACE_CLOUD, xmb_view{'d', 't'}, cloud.c_str()) &&
          menu_target_peek(&head) && head.kind == ROW_RECORD_CLOUD);
    CHECK_EQUAL(0, menu_row_count(&head, MENU_LIST_UPPER));
    CHECK_EQUAL(1, menu_row_count(&head, MENU_LIST_LOWER));
    CHECK(menu_row_at(&head, MENU_LIST_LOWER, 0).action == MENU_ACTION_INFO);
    menu_target target;
    CHECK(menu_target_read(&target));
    CHECK_EQUAL(std::string("11.8 GB / 15 GB"),
                std::string(menu_target_field(&target, ROW_FIELD_INFO)));
    menu_target_free(&target);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(GroupContentIsOfferedOnlyWhereTheSavesInTheCloudAreListed)
{
    const ConsoleFiles files;
    const std::string save = Record("S", "BLES00001-A", "BLES00001");
    const auto group_offered = [&](enum menu_place place)
    {
        menu_head head;
        bool offered = false;
        if (menu_target_write(place, xmb_view{'d', 't'}, save.c_str()) && menu_target_peek(&head))
        {
            for (int row = 0; row < menu_row_count(&head, MENU_LIST_UPPER); ++row)
            {
                offered = offered || menu_row_at(&head, MENU_LIST_UPPER, (uint32_t)row).section ==
                                         MENU_SECTION_GROUP;
            }
        }
        return offered;
    };
    CHECK(group_offered(MENU_PLACE_CLOUD));
    // In a game's folder, as the Saved Data Utility: Sort By only.
    CHECK(!group_offered(MENU_PLACE_GAME_FOLDER));
    CHECK(!group_offered(MENU_PLACE_OTHER));
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(MenuTargetIsKnownAgainAndItsNameLooksAtOnlyThePeekedBytes)
{
    const ConsoleFiles files;
    const std::string record = Record("S", "BLES00001-A", "BLES00001");
    const xmb_view shown{'d', 't'};
    CHECK(menu_target_write(MENU_PLACE_CLOUD, shown, record.c_str()));
    CHECK(menu_target_is(MENU_PLACE_CLOUD, shown, record.c_str()));
    CHECK(!menu_target_is(MENU_PLACE_GAME_FOLDER, shown, record.c_str()));
    CHECK(!menu_target_is(MENU_PLACE_CLOUD, xmb_view{'t', 't'}, record.c_str()));
    CHECK(
        !menu_target_is(MENU_PLACE_CLOUD, shown, Record("S", "BLES00001-B", "BLES00001").c_str()));
    menu_head head;
    CHECK(menu_target_peek(&head) && head.acts && head.kind == 'S' &&
          head.place == MENU_PLACE_CLOUD);
    // A key so long that the name is past what peek reads: no actions rather than a guess.
    const std::string longKey = "S\t" + std::string(150, 'k') + "\tBLES00001-A\tGame\tinfo\tSub" +
                                "\t01/11/2026\t1 KB\tDetail\tBLES00001";
    CHECK(menu_target_write(MENU_PLACE_CLOUD, shown, longKey.c_str()));
    CHECK(menu_target_peek(&head) && !head.acts);
    CHECK_EQUAL(1, menu_row_count(&head, MENU_LIST_LOWER));
    // Gone: neither the same nor peeked.
    std::remove((files.root + OWNS_MENU_TARGET).c_str());
    CHECK(!menu_target_is(MENU_PLACE_CLOUD, shown, longKey.c_str()) && !menu_target_peek(&head));
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(FocusSettlesOnceAfterItRestsAndMovesWhenItsPlaceChanges)
{
    focus_settle focus = {{nullptr, nullptr, 0, 0}, 0, 0};
    const int list = 0;
    const int other_list = 0;
    const int first = 1;
    const int second = 2;
    const uint64_t wait = 500000;
    const focus_place none = {nullptr, nullptr, 0, 0};
    const focus_place row = {&list, &first, 3, 10};
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &none, 0, wait)));
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &row, 1000, wait)));
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &row, 500999, wait)));
    CHECK_EQUAL(int(FOCUS_SETTLED), int(focus_settle_step(&focus, &row, 501000, wait)));
    // Once per place, however long it rests.
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &row, 9000000, wait)));
    // The same widget for another row, a list that got rows, another list: each another place.
    const focus_place reused = {&list, &first, 4, 10};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &reused, 9000001, wait)));
    const focus_place grown = {&list, &first, 4, 11};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &grown, 9000002, wait)));
    const focus_place elsewhere = {&other_list, &first, 4, 11};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &elsewhere, 9000003, wait)));
    const focus_place next = {&other_list, &second, 4, 11};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &next, 9000004, wait)));
    // None, then the same place again, starts the wait anew.
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &none, 9000005, wait)));
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &none, 99000000, wait)));
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &next, 99000001, wait)));
    CHECK_EQUAL(int(FOCUS_SETTLED), int(focus_settle_step(&focus, &next, 99500001, wait)));
}

namespace
{
/** A PARAM.SFO as a game writes one, with the keys the plugin reads and one it does not. */
std::string Sfo(const std::string &title, uint32_t attribute)
{
    struct Entry
    {
        std::string key;
        uint16_t format;
        std::string value;
    };
    std::string attributeValue(4, '\0');
    for (int i = 0; i < 4; ++i)
    {
        attributeValue[i] = static_cast<char>(attribute >> (8 * i));
    }
    const std::vector<Entry> entries{{"ATTRIBUTE", 0x0404, attributeValue},
                                     {"SUB_TITLE", 0x0204, std::string("Slot") + '\0'},
                                     {"TITLE", 0x0204, title + '\0'}};
    std::string index;
    std::string keys;
    std::string values;
    const auto little = [](uint32_t value, int bytes)
    {
        std::string out;
        for (int i = 0; i < bytes; ++i)
        {
            out += static_cast<char>(value >> (8 * i));
        }
        return out;
    };
    for (const Entry &entry : entries)
    {
        index += little(static_cast<uint32_t>(keys.size()), 2) + little(entry.format, 2) +
                 little(static_cast<uint32_t>(entry.value.size()), 4) +
                 little(static_cast<uint32_t>(entry.value.size()), 4) +
                 little(static_cast<uint32_t>(values.size()), 4);
        keys += entry.key + '\0';
        values += entry.value;
    }
    const uint32_t keysAt = static_cast<uint32_t>(20 + index.size());
    return std::string("\0PSF", 4) + little(0x101, 4) + little(keysAt, 4) +
           little(static_cast<uint32_t>(keysAt + keys.size()), 4) +
           little(static_cast<uint32_t>(entries.size()), 4) + index + keys + values;
}

/** A save folder of the user's savedata with its PARAM.SFO and a data file. */
void PutSave(const ConsoleFiles &files, const std::string &savedata, const std::string &name,
             const std::string &sfo, std::size_t dataBytes)
{
    std::filesystem::create_directories(files.root + savedata + "/" + name);
    if (!sfo.empty())
    {
        files.Put(savedata + "/" + name + "/PARAM.SFO", sfo);
    }
    files.Put(savedata + "/" + name + "/DATA.BIN", std::string(dataBytes, 'd'));
}

/** A save of a batch by its name; null when the batch has none. */
const batch_save *Find(const save_batch *batch, const std::string &name)
{
    const uint32_t at = save_batch_index(batch, name.c_str());
    return at < batch->count ? &batch->saves[at] : nullptr;
}
} // namespace

TEST(UsersSavesAreTheirSaveFoldersWithTheSizeTheSystemShowsAndTheirLock)
{
    const ConsoleFiles files;
    const std::string savedata = "/dev_hdd0/home/00000001/savedata";
    const std::string open = Sfo("Game One", 0);
    PutSave(files, savedata, "BLES00001-OPEN", open, 2048);
    PutSave(files, savedata, "BLES00001-LOCKED", Sfo("Game One", 1), 1);
    // Every save folder is a save, as the system lists and counts them; the app's own save is
    // never copied to the cloud, nor is a broken one, without a PARAM.SFO or with none readable.
    // A folder of a name no save folder can have is no save, nor is a file.
    PutSave(files, savedata, OWNS_PROFILE_SAVE, Sfo("Own Storage", 0), 1);
    PutSave(files, savedata, "BLES00001-NOSFO", "", 1);
    PutSave(files, savedata, "BLES00001-BADSFO", "not a PARAM.SFO", 1);
    PutSave(files, savedata, "bles00001-lower", open, 1);
    files.Put(savedata + "/LOOSE.BIN", "x");
    files.Put(savedata + "/BLES00001-FILE", "x");
    save_batch *batch = local_saves_of(savedata.c_str());
    CHECK(batch != nullptr && batch->count == 5);
    const batch_save *unlocked = batch != nullptr ? Find(batch, "BLES00001-OPEN") : nullptr;
    const batch_save *locked = batch != nullptr ? Find(batch, "BLES00001-LOCKED") : nullptr;
    for (const char *uncopied : {OWNS_PROFILE_SAVE, "BLES00001-NOSFO", "BLES00001-BADSFO"})
    {
        const batch_save *save = batch != nullptr ? Find(batch, uncopied) : nullptr;
        CHECK(save != nullptr && save->locked);
    }
    CHECK(unlocked != nullptr && !unlocked->locked && !unlocked->selected &&
          std::string(unlocked->title) == "Game One" && std::string(unlocked->updated).empty() &&
          std::string(unlocked->size).empty());
    // Each file in whole kilobytes, as the system's rows count them.
    CHECK(unlocked != nullptr &&
          unlocked->kilobytes == local_saves_file_kilobytes(open.size()) + 2);
    CHECK(locked != nullptr && locked->locked && locked->kilobytes == 2);
    // A save's date comes from its row, once the list made it; until then it has none.
    CHECK(unlocked != nullptr && std::string(unlocked->updated).empty());
    local_saves_set_date(batch, save_batch_index(batch, "BLES00001-OPEN"), "27/11/2026 8:40");
    CHECK(unlocked != nullptr && std::string(unlocked->updated) == "27/11/2026 8:40" &&
          std::string(unlocked->name) == "BLES00001-OPEN" &&
          std::string(unlocked->title) == "Game One");
    local_saves_set_date(batch, save_batch_index(batch, "BLES00001-OPEN"),
                         std::string(LOCAL_SAVES_DATE_BYTES + 10, '9').c_str());
    CHECK(unlocked != nullptr &&
          std::string(unlocked->updated).size() == LOCAL_SAVES_DATE_BYTES - 1 &&
          std::string(unlocked->name) == "BLES00001-OPEN");
    // Select All leaves out a save the selection list has not shown yet, as it may leave one out,
    // and the locked save.
    uint32_t kilobytes = 0;
    save_batch_select_all(batch, 1);
    CHECK(save_batch_selected(batch, &kilobytes) == 0 && kilobytes == 0);
    for (uint32_t i = 0; batch != nullptr && i < batch->count; ++i)
    {
        CHECK(batch->saves[i].unseen);
        batch->saves[i].unseen = 0;
    }
    save_batch_select_all(batch, 1);
    CHECK(save_batch_selected(batch, &kilobytes) == 1 && unlocked != nullptr && unlocked->selected);
    save_batch_free(batch);
    CHECK(local_saves_of("/dev_hdd0/home/00000009/savedata") == nullptr);
    std::filesystem::create_directories(files.root + "/dev_hdd0/home/00000002/savedata");
    CHECK(local_saves_of("/dev_hdd0/home/00000002/savedata") == nullptr);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(SaveSizeIsCountedAFileAtATimeInWholeKilobytesAsTheSystemShowsIt)
{
    CHECK_EQUAL(0u, local_saves_file_kilobytes(0));
    CHECK_EQUAL(1u, local_saves_file_kilobytes(1));
    CHECK_EQUAL(1u, local_saves_file_kilobytes(1024));
    CHECK_EQUAL(2u, local_saves_file_kilobytes(1025));
    // A test save the system's row showed as 51 KB.
    CHECK_EQUAL(51u, local_saves_file_kilobytes(2740) + local_saves_file_kilobytes(32768) +
                         local_saves_file_kilobytes(13381) + local_saves_file_kilobytes(2048));
}

TEST(ParamSfoAttributeAndTitleAreReadOnlyFromAWholeParamSfo)
{
    const std::string sfo = Sfo("Game One", 3);
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(sfo.data());
    char title[LOCAL_SAVES_TITLE_MAX + 1];
    CHECK(local_saves_sfo_locked(bytes, sfo.size()));
    CHECK_EQUAL(std::size_t(8), local_saves_sfo_title(bytes, sfo.size(), title, sizeof title));
    CHECK_EQUAL(std::string("Game One"), std::string(title));
    CHECK(!local_saves_sfo_locked(reinterpret_cast<const uint8_t *>(Sfo("A", 2).data()), 30));
    // Cut short, or not a PARAM.SFO: nothing is read past its bytes.
    for (std::size_t cut = 0; cut < sfo.size(); ++cut)
    {
        local_saves_sfo_locked(bytes, cut);
        local_saves_sfo_title(bytes, cut, title, sizeof title);
    }
    CHECK(!local_saves_sfo_locked(reinterpret_cast<const uint8_t *>("PSF\0"), 4));
    CHECK_EQUAL(std::size_t(3), local_saves_sfo_title(bytes, sfo.size(), title, 4));
}

TEST(TheUploadRowIsFoundByItsKeyAndOpensNoOptionsMenu)
{
    CHECK(row_record_found_by_key(ROW_RECORD_UPLOAD) && row_record_found_by_key(ROW_RECORD_CLOUD));
    CHECK(!row_record_found_by_key(ROW_RECORD_SAVE) && !row_record_found_by_key(ROW_RECORD_GAME));
    CHECK(row_record_kind_known(ROW_RECORD_UPLOAD) && !row_record_kind_known('X'));
    CHECK(row_record_valid(ROW_RECORD_UPLOAD, ROW_UPLOAD_FIELDS) &&
          !row_record_valid(ROW_RECORD_UPLOAD, ROW_UPLOAD_FIELDS - 1));
    const menu_head head = {MENU_PLACE_CLOUD, {'d', 't'}, ROW_RECORD_UPLOAD, 0};
    CHECK(menu_row_count(&head, MENU_LIST_LOWER) == 0 &&
          menu_row_count(&head, MENU_LIST_UPPER) == 0);
}
