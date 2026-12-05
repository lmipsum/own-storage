// SPDX-License-Identifier: GPL-3.0-or-later
// What the app writes and the plugins read, and the other way round, each side's own code on both
// ends: the app's selection views and rows' index read by the save menu, and the save menu's
// actions for several saves read by the app.
#include "../Check.h"
#include "ConsoleFiles.h"
#include "Stubs.h"

#include "app/XmbLists.h"
#include "app/XmbPick.h"

extern "C"
{
#include "app_action.h"
#include "copy_conflict.h"
#include "db_field.h"
#include "made_rows.h"
#include "row_time.h"
#include "list_row_key.h"
#include "owns_paths.h"
#include "row_index.h"
#include "save_batch.h"
#include "vsh_types.h"
}

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
const XmbPlace kPlace{"/dev_hdd0/xmlhost/game_plugin/", "/dev_hdd0/game/OWNS00001/USRDIR/xmb/",
                      "/dev_hdd0/game/OWNS00001/USRDIR/xmb_action.txt", "/dev_hdd0/tmp/launch"};
const char kBackslash = 0x5c;

XmbSave Save(const std::string &name, const std::string &subtitle, const std::string &modified,
             const std::string &detail)
{
    XmbSave save;
    save.name = name;
    save.title = "Game & <\"Title\">";
    save.subtitle = subtitle;
    save.updated = modified.substr(0, 10);
    save.size = "64 KB";
    save.info = save.updated + "  " + save.size;
    save.detail = detail;
    save.modified = modified;
    save.titleId = name.substr(0, 9);
    save.downloaded = false;
    return save;
}

/** The names a view's file lists, in its order, as the app wrote them. */
std::vector<std::string> ViewNames(const std::string &file)
{
    const std::string start = "<Pair key=\"Ps3SaveData:Common.fileName\"><String>";
    std::vector<std::string> names;
    for (std::size_t at = file.find(start); at != std::string::npos; at = file.find(start, at + 1))
    {
        const std::size_t name = at + start.size();
        names.push_back(file.substr(name, file.find('<', name) - name));
    }
    return names;
}

/** The action file's content once the save menu wrote it. */
std::string Action(const ConsoleFiles &files)
{
    return files.Get(OWNS_ACTION_FILE);
}

/** A batch of saves of these names, as the selection page has them. */
std::vector<batch_save> Saves(const std::vector<const char *> &names, bool selected)
{
    std::vector<batch_save> saves;
    for (const char *name : names)
    {
        saves.push_back(
            batch_save{name, "", "", "", 1, static_cast<std::uint8_t>(selected), 0, 0, 0, 0});
    }
    return saves;
}

/** A save_batch over saves, whose flexible array the C side lays out. */
struct TestBatch
{
    explicit TestBatch(const std::vector<batch_save> &saves)
        : bytes(sizeof(save_batch) + saves.size() * sizeof(batch_save))
    {
        batch()->count = static_cast<std::uint32_t>(saves.size());
        if (!saves.empty())
        {
            std::memcpy(batch()->saves, saves.data(), saves.size() * sizeof(batch_save));
        }
    }

    save_batch *batch()
    {
        return reinterpret_cast<save_batch *>(bytes.data());
    }

    std::vector<unsigned char> bytes;
};
/** A record's fields, as the rows' index has them, by the row's key. */
std::map<std::string, std::vector<std::string>> IndexByKey(const std::string &index)
{
    std::map<std::string, std::vector<std::string>> rows;
    std::istringstream lines(index);
    for (std::string line; std::getline(lines, line);)
    {
        std::vector<std::string> fields;
        std::istringstream parts(line);
        for (std::string field; std::getline(parts, field, '	');)
        {
            fields.push_back(field);
        }
        if (fields.size() > 4)
        {
            rows[fields[1]] = fields;
        }
    }
    return rows;
}
} // namespace

TEST(EveryRowOfEveryViewIsItsOwnSaveEvenAmongRowsAlike)
{
    // A and B show the same texts: one game, stored the same day, of the same size.
    std::vector<XmbGame> games{
        XmbGame{"Alpha",
                "BLES00001",
                {Save("BLES00001-A", "First", "2026-03-01T10:00:00.000Z", "a"),
                 Save("BLES00001-B", "Second", "2026-03-01T11:00:00.000Z", "b"),
                 Save("BLES00001-C", "Third", "2026-04-01T10:00:00.000Z", "c")}},
        XmbGame{
            "Beta", "BLUS00002", {Save("BLUS00002-D", "Fourth", "2026-05-01T10:00:00.000Z", "")}}};
    const std::vector<std::string> all{"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLUS00002-D"};
    for (const XmbSort sort : {XmbSort::DateNewest, XmbSort::Title})
    {
        for (const XmbGroup group : {XmbGroup::ByTitle, XmbGroup::All})
        {
            const XmbLists lists =
                MakeXmbLists(kPlace, true, true, "", games, XmbView{sort, group});
            const ConsoleFiles files;
            for (const XmbFile &file : lists.files)
            {
                files.Put(kPlace.directory + file.name, file.content);
            }
            const auto index = IndexByKey(files.Get(std::string(kPlace.directory) + xmbRowsFile));
            std::vector<std::string> shown;
            const auto read = [&](const std::string &url)
            {
                const int32_t rows = list_row_count(url.c_str());
                char key[LIST_ROW_KEY_BYTES];
                for (int32_t at = 0; at < rows; ++at)
                {
                    CHECK(list_row_key(url.c_str(), at, key));
                    const auto row = index.find(key);
                    CHECK(row != index.end());
                    if (row == index.end())
                    {
                        continue;
                    }
                    char *record =
                        row_index_find(row->second[3].c_str(), row->second[4].c_str(), key);
                    CHECK(record != nullptr);
                    if (record != nullptr)
                    {
                        const std::string text(record);
                        vsh_delete(record);
                        shown.push_back(text.substr(0, 2) == "S	" ? row->second[2] : "folder");
                    }
                }
                CHECK(!list_row_key(url.c_str(), rows, key));
            };
            const std::string saves = "xmb://localhost" + std::string(kPlace.directory) +
                                      xmbSavesFile + "#owns_saves_view";
            if (group == XmbGroup::ByTitle)
            {
                char key[LIST_ROW_KEY_BYTES];
                for (int32_t at = 0; at < list_row_count(saves.c_str()); ++at)
                {
                    CHECK(list_row_key(saves.c_str(), at, key));
                    read(saves + "." + key);
                }
            }
            else
            {
                read(saves);
            }
            std::sort(shown.begin(), shown.end());
            CHECK(shown == all);
            // The texts alone tell A and B apart nowhere.
            const auto a = std::find_if(index.begin(), index.end(), [](const auto &row)
                                        { return row.second[2] == "BLES00001-A"; });
            CHECK(a != index.end() &&
                  row_index_find(a->second[3].c_str(), a->second[4].c_str(), nullptr) == nullptr);
        }
    }
}

TEST(EverySelectionViewTheAppWritesIsTheBatchThePluginReads)
{
    const std::string longDetail(5000, kBackslash);
    std::vector<XmbGame> games{
        XmbGame{
            "Alpha",
            "BLES00001",
            {Save("BLES00001-B", "Second\tslot", "2026-03-01T10:00:00.000Z", "Lv 2\nGold"),
             Save("BLES00001-A", "First", "2026-02-01T10:00:00.000Z", longDetail),
             Save("BLES00001-lower", "Odd", "2026-04-01T10:00:00.000Z", "x"),
             Save("BLES00001-" + std::string(40, 'Z'), "Long", "2026-01-01T10:00:00.000Z", "y")}},
        XmbGame{
            "Beta", "BLUS00002", {Save("BLUS00002-C", "Third", "2026-05-01T10:00:00.000Z", "")}}};
    const XmbLists lists = MakeXmbLists(kPlace, true, true, "", games,
                                        XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
    const ConsoleFiles files;
    for (const XmbFile &file : lists.files)
    {
        files.Put(kPlace.directory + file.name, file.content);
    }
    std::map<std::string, std::string> texts;
    int views = 0;
    for (const XmbFile &file : lists.files)
    {
        if (file.name.compare(0, 12, "owns_select_") != 0)
        {
            continue;
        }
        ++views;
        const std::string view = file.name.substr(0, file.name.size() - 4);
        const std::vector<std::string> expected = ViewNames(file.content);
        save_batch *batch = save_batch_of_view(view.c_str());
        CHECK(batch != nullptr);
        if (batch == nullptr)
        {
            continue;
        }
        bool same = batch->count == expected.size();
        for (std::uint32_t i = 0; same && i < batch->count; ++i)
        {
            same = expected[i] == batch->saves[i].name && !batch->saves[i].selected;
            save_batch_read_texts(
                batch->saves[i].name,
                [](const char *subtitle, const char *detail, void *data)
                {
                    auto &found = *static_cast<std::map<std::string, std::string> *>(data);
                    found[subtitle] = detail;
                },
                &texts);
        }
        CHECK(same);
        save_batch_free(batch);
    }
    // Both sorts, all saves and each game's.
    CHECK_EQUAL(6, views);
    // The plugin reads the texts the app wrote, unescaped, cut as the app cut them.
    CHECK_EQUAL(std::string("Lv 2\nGold"), texts["Second\tslot"]);
    CHECK_EQUAL(std::string(1024, kBackslash), texts["First"]);
    CHECK(texts.count("Odd") == 0 && texts.count("Long") == 0);
    CHECK_EQUAL(std::size_t(3), texts.size());
    // The game's batch has the saves an action may take, the one save's batch its one.
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 2);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(TheSavesInTheCloudRowIsFoundByItsKeyWithItsFreeSpace)
{
    const std::vector<XmbGame> games{XmbGame{
        "Alpha", "BLES00001", {Save("BLES00001-A", "First", "2026-03-01T10:00:00.000Z", "")}}};
    const ConsoleFiles files;
    for (const XmbFile &file : MakeXmbLists(kPlace, true, true, "11.8 GB / 15 GB", games,
                                            XmbView{XmbSort::DateNewest, XmbGroup::ByTitle})
                                   .files)
    {
        files.Put(kPlace.directory + file.name, file.content);
    }
    // The menu's list as the XMB opens it: from the folder row of the app's category entry.
    const std::string menu = "xmb://localhost" + std::string(kPlace.directory) + xmbFolderFile +
                             "#owns_folder_view.owns_folder";
    char key[LIST_ROW_KEY_BYTES];
    bool found = false;
    for (int32_t at = 0; at < list_row_count(menu.c_str()) && !found; ++at)
    {
        // The index keeps no title of the row: only its key finds it, whatever the XMB shows.
        char *record = list_row_key(menu.c_str(), at, key)
                           ? row_index_find("Stockage en ligne", "11.8 GB / 15 GB", key)
                           : nullptr;
        if (record != nullptr)
        {
            const std::string text(record);
            vsh_delete(record);
            found =
                text.compare(0, 2, "C\t") == 0 && text.find("11.8 GB / 15 GB") != std::string::npos;
        }
    }
    CHECK(found);
    // The row that copies the console's saves to the cloud: the system's title, by its key.
    bool upload = false;
    for (int32_t at = 0; at < list_row_count(menu.c_str()) && !upload; ++at)
    {
        char *record = list_row_key(menu.c_str(), at, key)
                           ? row_index_find("Copier plusieurs", "", key)
                           : nullptr;
        if (record != nullptr)
        {
            upload = std::string(record).compare(0, 2, "U\t") == 0;
            vsh_delete(record);
        }
    }
    CHECK(upload);
    // Signed out, the row is not listed, and the index has none.
    const ConsoleFiles out;
    for (const XmbFile &file : MakeXmbLists(kPlace, false, true, "", games,
                                            XmbView{XmbSort::DateNewest, XmbGroup::ByTitle})
                                   .files)
    {
        out.Put(kPlace.directory + file.name, file.content);
    }
    CHECK(out.Get(std::string(kPlace.directory) + xmbRowsFile).find("C\t") == std::string::npos);
    CHECK(out.Get(std::string(kPlace.directory) + xmbRowsFile).find("U\t") == std::string::npos);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(EverySaveAndGameFolderDeleteIsTheBatchTheAppReads)
{
    std::vector<XmbGame> games{
        XmbGame{"Alpha",
                "BLES00001",
                {Save("BLES00001-B", "Second", "2026-03-01T10:00:00.000Z", ""),
                 Save("BLES00001-A", "First", "2026-02-01T10:00:00.000Z", "")}},
        XmbGame{
            "Beta", "BLUS00002", {Save("BLUS00002-C", "Third", "2026-05-01T10:00:00.000Z", "")}}};
    const XmbLists lists = MakeXmbLists(kPlace, true, true, "", games,
                                        XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + OWNS_APP_DIR);
    for (const XmbFile &file : lists.files)
    {
        files.Put(kPlace.directory + file.name, file.content);
    }
    const auto deleted = [&](save_batch *saves)
    {
        XmbBatch batch;
        const bool read = saves != nullptr &&
                          app_action_write_batch(APP_ACTION_DELETE_SAVES, saves) &&
                          ReadXmbBatch(Action(files), batch);
        if (saves != nullptr)
        {
            save_batch_free(saves);
        }
        CHECK(read && batch.action == XmbBatchAction::Delete);
        std::sort(batch.names.begin(), batch.names.end());
        return batch.names;
    };
    // As a save's Delete and its game folder's write it: Delete Multiple's delete of their saves.
    CHECK(deleted(save_batch_of_save("BLUS00002-C")) == std::vector<std::string>{"BLUS00002-C"});
    CHECK(deleted(save_batch_of_game("BLES00001")) ==
          (std::vector<std::string>{"BLES00001-A", "BLES00001-B"}));
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(EveryActionTheSaveMenuWritesIsTheBatchTheAppReads)
{
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + OWNS_APP_DIR);
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLUS00002_C"}, true));
    saves.batch()->saves[1].selected = 0;
    char line[32];
    const destination user{DESTINATION_USER, 2, nullptr};
    CHECK(app_action_copy_line(&user, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    XmbBatch batch;
    CHECK(ReadXmbBatch(Action(files), batch));
    CHECK(batch.action == XmbBatchAction::CopyToUser && batch.destination == "00000002");
    CHECK(batch.names == (std::vector<std::string>{"BLES00001-A", "BLUS00002_C"}));
    const destination usb{DESTINATION_USB, 7, nullptr};
    CHECK(app_action_copy_line(&usb, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), batch));
    CHECK(batch.action == XmbBatchAction::CopyToUsb && batch.destination == "007");
    CHECK(app_action_write_batch(APP_ACTION_DELETE_SAVES, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), batch));
    CHECK(batch.action == XmbBatchAction::Delete && batch.destination.empty() &&
          batch.names.size() == 2);
    CHECK(app_action_write_batch(APP_ACTION_UPLOAD_SAVES, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), batch));
    CHECK(batch.action == XmbBatchAction::Upload && batch.destination.empty() &&
          batch.names == (std::vector<std::string>{"BLES00001-A", "BLUS00002_C"}) &&
          batch.overwrites.empty());
    // A save the user chose to replace in the cloud is marked so, for the app to replace only it.
    saves.batch()->saves[2].overwrite = 1;
    CHECK(app_action_write_batch(APP_ACTION_UPLOAD_SAVES, saves.batch()));
    CHECK(Action(files) == "upload\nBLES00001-A\n+BLUS00002_C");
    CHECK(ReadXmbBatch(Action(files), batch));
    CHECK(batch.names == (std::vector<std::string>{"BLES00001-A", "BLUS00002_C"}) &&
          batch.overwrites == (std::vector<std::string>{"BLUS00002_C"}));
    // A destination's number wider than its digits, or no room: no line, so no action.
    const destination wide{DESTINATION_USB, 1000, nullptr};
    CHECK_EQUAL(std::size_t(0), app_action_copy_line(&wide, line, sizeof line));
    CHECK_EQUAL(std::size_t(0), app_action_copy_line(&user, line, 12));
    // A name the app would refuse is never written: nothing is left for it to read.
    TestBatch odd(Saves({"BLES00001-A", "../BLES00001-B"}, true));
    std::remove((files.root + OWNS_ACTION_FILE).c_str());
    CHECK(!app_action_write_batch(APP_ACTION_DELETE_SAVES, odd.batch()));
    CHECK(!files.Has(OWNS_ACTION_FILE));
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}

TEST(ConflictsInTheCloudAreTheSavesItHasAndOnlyThoseAnsweredOverwriteAreReplaced)
{
    TestBatch cloud(Saves({"BLES00001-A", "BLES00001-C", "BLES00001-D"}, false));
    const destination where{DESTINATION_CLOUD, 0, cloud.batch()};
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, true));
    save_batch *picked = saves.batch();
    CHECK_EQUAL(3u, copy_conflict_count(&where, picked));
    CHECK_EQUAL(0u, copy_conflict_next(&where, picked, 0));
    CHECK_EQUAL(2u, copy_conflict_next(&where, picked, 1));
    // Overwrite on the first: it stays selected, marked; the next conflict is C.
    CHECK_EQUAL(2u, copy_conflict_answer(&where, picked, 0, 1, 0));
    CHECK(picked->saves[0].selected && picked->saves[0].overwrite);
    // Do Not Save with Apply to All: C and D stay behind, and no conflict is left.
    CHECK_EQUAL(4u, copy_conflict_answer(&where, picked, 2, 0, 1));
    CHECK(!picked->saves[2].selected && !picked->saves[2].overwrite && !picked->saves[3].selected);
    // B, which the cloud has not, goes as it was, unmarked.
    CHECK(picked->saves[1].selected && !picked->saves[1].overwrite);
    // Overwrite with Apply to All marks every conflict after it too.
    TestBatch again(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, true));
    CHECK_EQUAL(4u, copy_conflict_answer(&where, again.batch(), 0, 1, 1));
    CHECK(again.batch()->saves[2].overwrite && again.batch()->saves[3].overwrite &&
          !again.batch()->saves[1].overwrite);
    // A cloud read as empty has no conflict.
    TestBatch none(std::vector<batch_save>{});
    const destination empty{DESTINATION_CLOUD, 0, none.batch()};
    CHECK_EQUAL(4u, copy_conflict_next(&empty, picked, 0));
}

TEST(OnlySavesWhoseRowsTheListMadeAreSelectableAndAFullTableLeavesItsSaveOut)
{
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C"}, false));
    save_batch *batch = saves.batch();
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        batch->saves[i].unseen = 1;
    }
    made_rows made{};
    int items[MADE_ROWS_MAX + 1];
    // As many rows as saves are not yet those saves: none is listed by the count alone.
    CHECK(made_rows_note_list(batch, 3) && batch->listed == 3);
    CHECK(!made_rows_note_list(batch, 3));
    save_batch_select_all(batch, 1);
    uint32_t kilobytes = 0;
    CHECK_EQUAL(0u, save_batch_selected(batch, &kilobytes));
    // A row made is its save: listed, selectable, found by its item.
    CHECK(made_rows_note(&made, batch, &items[0], 1) == &batch->saves[1]);
    CHECK(!batch->saves[1].unseen && made_rows_save(&made, batch, &items[0]) == 1);
    save_batch_select_all(batch, 1);
    CHECK(save_batch_selected(batch, &kilobytes) == 1 && batch->saves[1].selected);
    // A row of no save of the batch is none; a row let go of is forgotten.
    CHECK(made_rows_note(&made, batch, &items[1], batch->count) == nullptr);
    CHECK_EQUAL(batch->count, made_rows_save(&made, batch, &items[1]));
    made_rows_forget(&made, &items[0]);
    CHECK_EQUAL(batch->count, made_rows_save(&made, batch, &items[0]));
    // With the table full, the save of one more row is left unlisted and unselected.
    for (int i = 0; i < MADE_ROWS_MAX; ++i)
    {
        CHECK(made_rows_note(&made, batch, &items[i], 0) != nullptr);
    }
    batch->saves[2].unseen = 0;
    batch->saves[2].selected = 1;
    CHECK(made_rows_note(&made, batch, &items[MADE_ROWS_MAX], 2) == nullptr);
    CHECK(batch->saves[2].unseen && !batch->saves[2].selected);
    CHECK_EQUAL(batch->count, made_rows_save(&made, batch, &items[MADE_ROWS_MAX]));
}

TEST(AStoredTimeIsShownOnlyWithEveryFieldInItsRange)
{
    // Seconds, minutes, hours, the day, the month from 0 and the years from 1900, big-endian.
    const auto bytes = [](std::vector<int32_t> fields)
    {
        std::vector<uint8_t> out;
        for (int32_t field : fields)
        {
            for (int shift = 24; shift >= 0; shift -= 8)
            {
                out.push_back(static_cast<uint8_t>(static_cast<uint32_t>(field) >> shift));
            }
        }
        return out;
    };
    row_time time{};
    CHECK(row_time_read(bytes({7, 11, 10, 27, 10, 126}).data(), &time));
    CHECK(time.year == 2026 && time.month == 11 && time.day == 27 && time.hour == 10 &&
          time.minute == 11 && time.second == 7);
    CHECK(!row_time_read(bytes({7, 60, 10, 27, 10, 126}).data(), &time));
    CHECK(!row_time_read(bytes({7, -1, 10, 27, 10, 126}).data(), &time));
    CHECK(!row_time_read(bytes({60, 11, 10, 27, 10, 126}).data(), &time));
    CHECK(!row_time_read(bytes({7, 11, 24, 27, 10, 126}).data(), &time));
    CHECK(!row_time_read(bytes({7, 11, 10, 0, 10, 126}).data(), &time));
    CHECK(!row_time_read(bytes({7, 11, 10, 27, 12, 126}).data(), &time));
    CHECK(!row_time_read(bytes({7, 11, 10, 27, 10, 8100}).data(), &time));
}

TEST(SelectAllTakesTheSavesTheDatabaseListsAndOnlyTheUsersOwnFolders)
{
    TestBatch saves(
        Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "OWNS00001-PROFILE"}, false));
    save_batch *batch = saves.batch();
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        batch->saves[i].unseen = 1;
    }
    batch->saves[3].locked = 1;
    // The database's answer: A and C, the app's own save, and a name no folder of the batch has.
    std::vector<queried_save> listed(4);
    const std::vector<std::pair<const char *, uint32_t>> answer{
        {"BLES00001-C", 30}, {"BLES00009-GONE", 9}, {"BLES00001-A", 10}, {"OWNS00001-PROFILE", 1}};
    for (std::size_t i = 0; i < answer.size(); ++i)
    {
        std::snprintf(listed[i].name, sizeof listed[i].name, "%s", answer[i].first);
        listed[i].kilobytes = answer[i].second;
        listed[i].sized = 1;
    }
    save_batch_place_query(batch, listed.data(), 4);
    CHECK(listed[0].at == 2 && listed[1].at == batch->count && listed[2].at == 0 &&
          listed[3].at == 3);
    save_batch_note_query(batch, listed.data(), 4);
    CHECK(batch->query_known);
    // Select All takes A and C at once, with the database's sizes; not B, which it does not list,
    // nor the locked save, nor a name the user has no folder of.
    save_batch_select_all(batch, 1);
    uint32_t kilobytes = 0;
    CHECK(save_batch_selected(batch, &kilobytes) == 2 && kilobytes == 40);
    CHECK(batch->saves[0].selected && !batch->saves[1].selected && batch->saves[2].selected &&
          !batch->saves[3].selected);
    // B, once its row is made, can be ticked by hand, but Select All still leaves it out.
    batch->saves[1].unseen = 0;
    save_batch_select_all(batch, 1);
    CHECK(!batch->saves[1].selected);
    // A record without a size leaves the folder's.
    TestBatch unsized(Saves({"BLES00001-A"}, false));
    queried_save bare{};
    std::snprintf(bare.name, sizeof bare.name, "%s", "BLES00001-A");
    save_batch_place_query(unsized.batch(), &bare, 1);
    save_batch_note_query(unsized.batch(), &bare, 1);
    CHECK(unsized.batch()->saves[0].kilobytes == 1 && unsized.batch()->saves[0].queried);
    // Without an answer, Select All takes the saves the list has shown.
    TestBatch shown(Saves({"BLES00001-A", "BLES00001-B"}, false));
    shown.batch()->saves[0].unseen = 1;
    save_batch_select_all(shown.batch(), 1);
    CHECK(!shown.batch()->saves[0].selected && shown.batch()->saves[1].selected);
}

TEST(DatabaseFieldsAreTextsWithOrWithoutTheirNulAndSizesOfEightBytes)
{
    const auto bytes = [](const std::string &text)
    { return std::vector<uint8_t>(text.begin(), text.end()); };
    const std::string folder = "/dev_hdd0/home/00000001/savedata";
    std::vector<uint8_t> exact = bytes(folder);
    std::vector<uint8_t> with_nul = bytes(folder + std::string(1, '\0'));
    std::vector<uint8_t> padded = bytes(folder + std::string(3, '\0'));
    std::vector<uint8_t> longer = bytes(folder + "/X");
    std::vector<uint8_t> after_nul = bytes(folder + std::string(1, '\0') + "X");
    CHECK(db_field_is(exact.data(), exact.size(), folder.c_str()));
    CHECK(db_field_is(with_nul.data(), with_nul.size(), folder.c_str()));
    CHECK(db_field_is(padded.data(), padded.size(), folder.c_str()));
    CHECK(!db_field_is(longer.data(), longer.size(), folder.c_str()));
    CHECK(!db_field_is(after_nul.data(), after_nul.size(), folder.c_str()));
    CHECK(!db_field_is(exact.data(), exact.size() - 1, folder.c_str()));
    CHECK(!db_field_is(nullptr, 0, folder.c_str()));
    char name[SAVE_FOLDER_NAME_MAX + 1];
    std::vector<uint8_t> save = bytes("BLES00001-A");
    std::vector<uint8_t> save_nul = bytes(std::string("BLES00001-A") + std::string(2, '\0'));
    CHECK(db_field_name(save.data(), save.size(), name) == 11 &&
          std::string(name) == "BLES00001-A");
    CHECK(db_field_name(save_nul.data(), save_nul.size(), name) == 11);
    std::vector<uint8_t> trailing = bytes(std::string("BLES00001-A") + std::string(1, '\0') + "B");
    std::vector<uint8_t> too_long = bytes(std::string(SAVE_FOLDER_NAME_MAX + 1, 'A'));
    std::vector<uint8_t> longest = bytes(std::string(SAVE_FOLDER_NAME_MAX, 'A'));
    std::vector<uint8_t> path = bytes("../BLES00001-A");
    CHECK(db_field_name(trailing.data(), trailing.size(), name) == 0 && name[0] == '\0');
    CHECK(db_field_name(too_long.data(), too_long.size(), name) == 0);
    CHECK(db_field_name(longest.data(), longest.size(), name) == SAVE_FOLDER_NAME_MAX);
    CHECK(db_field_name(path.data(), path.size(), name) == 0);
    CHECK(db_field_name(nullptr, 4, name) == 0);
    uint32_t kilobytes = 7;
    const uint8_t size[8] = {0, 0, 0, 0, 0, 0, 0, 51};
    const uint8_t huge[8] = {0, 0, 0, 1, 0, 0, 0, 51};
    CHECK(db_field_kilobytes(size, 8, &kilobytes) && kilobytes == 51);
    kilobytes = 7;
    CHECK(!db_field_kilobytes(huge, 8, &kilobytes) && kilobytes == 7);
    CHECK(!db_field_kilobytes(size, 4, &kilobytes) && !db_field_kilobytes(nullptr, 8, &kilobytes));
}
