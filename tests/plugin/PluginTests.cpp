// SPDX-License-Identifier: GPL-3.0-or-later
// The plugins' file reading on the PC: the app's row index and selection views, read a line and a
// part at a time, whatever size the parts come in.
#include "../Check.h"
#include "ConsoleFiles.h"
#include "Stubs.h"

extern "C"
{
#include "file_lines.h"
#include "row_index.h"
#include "list_row_key.h"
#include "save_batch.h"
#include "vsh_types.h"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
// Read sizes around the reader's own part (1024) and a view line's name.
const std::size_t kReadCaps[] = {0, 1, 2, 7, 47, 48, 49, 511, 1023, 1024, 1025};

/** A row index record of a save, its fields as the app writes them. */
std::string SaveRecord(const std::string &name, const std::string &subtitle,
                       const std::string &size)
{
    const std::string game = name.substr(0, 9);
    return "S\tk_" + name + "\t" + name + "\tGame " + game + "\t" + subtitle + "\\n01/11/2026" +
           "\t" + subtitle + "\t01/11/2026  12:00\t" + size + "\tLevel 1\\nGold \\\\ 2\t" + game +
           "\n";
}

/** A line of a view's file that names a save, as the app's XmbLists writes it. */
std::string ViewName(const std::string &name)
{
    return "\t\t\t\t<Pair key=\"Ps3SaveData:Common.fileName\"><String>" + name +
           "</String></Pair>\n";
}

/** A view's file of names, in their order, with the lines around them. */
std::string ViewFile(const std::string &id, const std::vector<std::string> &names)
{
    std::string file = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<XMBML version=\"1.0\">\n"
                       "\t<View id=\"" +
                       id + "\">\n\t\t<Attributes>\n";
    for (const std::string &name : names)
    {
        file += "\t\t\t<Table key=\"k_" + name + "\">\n" +
                "\t\t\t\t<Pair key=\"Ps3SaveData:Common.title\"><String>T &amp; "
                "&lt;x&gt;</String></Pair>\n" +
                "\t\t\t\t<Pair key=\"Ps3SaveData:Ps3SaveData.subTitle\"><String>Sub " + name +
                "</String></Pair>\n" +
                "\t\t\t\t<Pair key=\"Ps3SaveData:Common.dirPath\"><String>"
                "/dev_hdd0/home/00000001/savedata</String></Pair>\n" +
                ViewName(name) + "\t\t\t</Table>\n";
    }
    return file + "\t\t</Attributes>\n\t</View>\n</XMBML>\n";
}

/** 100 games of 20 saves each: the row index, and the names newest last. */
std::vector<std::string> PutLargeLibrary(const ConsoleFiles &files)
{
    std::string rows;
    std::vector<std::string> names;
    for (int game = 0; game < 100; ++game)
    {
        char id[16];
        std::snprintf(id, sizeof id, "BLES%05d", game);
        rows += std::string("G\tg_") + id + "\t" + id + "\tGame\tinfo\t20\n";
        for (int slot = 0; slot < 20; ++slot)
        {
            char name[32];
            std::snprintf(name, sizeof name, "%s-SLOT%02d", id, slot);
            names.push_back(name);
            rows += SaveRecord(name, std::string("Sub\\t") + name, slot == 0 ? "2 MB" : "64 KB");
        }
    }
    files.Put(kRows, rows);
    return names;
}

std::vector<std::string> LinesOf(const char *path)
{
    std::vector<std::string> lines;
    file_lines_read(
        path,
        [](char *line, std::size_t length, void *data)
        {
            // A line too long to read shows as a mark of its own.
            static_cast<std::vector<std::string> *>(data)->push_back(
                line != nullptr ? std::string(line, length) : std::string("<skipped>"));
            return 1;
        },
        &lines);
    return lines;
}

/** Whether the code under test left no file open and nothing on the VSH's heap. */
bool LeftNothing()
{
    return stub_fs_open_files() == 0 && stub_heap_blocks() == 0;
}
} // namespace

TEST(FileLinesAreReadWhateverSizeThePartsComeIn)
{
    const ConsoleFiles files;
    files.Put("/dev_hdd0/a.txt", "one\r\n\ntwo\nlast without an end");
    const std::vector<std::string> expected{"one", "", "two", "last without an end"};
    for (const std::size_t cap : kReadCaps)
    {
        stub_fs_set_read_cap(cap);
        CHECK(LinesOf("/dev_hdd0/a.txt") == expected);
    }
    CHECK(LeftNothing());
}

TEST(FileLinesSkipALineTooLongAndStopWhenAskedTo)
{
    const ConsoleFiles files;
    const std::string longest(FILE_LINE_MAX_BYTES - 1, 'x');
    files.Put("/dev_hdd0/ok.txt", longest + "\nnext\n");
    files.Put("/dev_hdd0/long.txt", longest + "x\nnext\n");
    CHECK(LinesOf("/dev_hdd0/ok.txt") == (std::vector<std::string>{longest, "next"}));
    files.Put("/dev_hdd0/last.txt", "first\n" + longest + "xx");
    for (const std::size_t cap : kReadCaps)
    {
        stub_fs_set_read_cap(cap);
        CHECK(LinesOf("/dev_hdd0/long.txt") == (std::vector<std::string>{"<skipped>", "next"}));
        CHECK(LinesOf("/dev_hdd0/last.txt") == (std::vector<std::string>{"first", "<skipped>"}));
    }
    stub_fs_set_read_cap(0);
    CHECK(!file_lines_read(
        "/dev_hdd0/ok.txt", [](char *, std::size_t, void *) { return 0; }, nullptr));
    CHECK(!file_lines_read(
        "/dev_hdd0/missing.txt", [](char *, std::size_t, void *) { return 1; }, nullptr));
    CHECK(LeftNothing());
}

TEST(SelectionViewOfALargeLibraryIsReadInItsOrderWithLittleHeap)
{
    const ConsoleFiles files;
    std::vector<std::string> names = PutLargeLibrary(files);
    std::vector<std::string> shown(names.rbegin(), names.rend());
    files.Put(std::string(kLists) + "owns_select_d.xml", ViewFile("owns_select_d", shown));
    const auto rowsBytes = std::filesystem::file_size(files.root + kRows);
    const auto viewBytes = std::filesystem::file_size(files.root + kLists + "owns_select_d.xml");
    for (const std::size_t cap : kReadCaps)
    {
        stub_fs_set_read_cap(cap);
        stub_heap_take_peak();
        save_batch *batch = save_batch_of_view("owns_select_d");
        // Neither file is held whole: on the heap there was never more than the batch, the view's
        // names (32 bytes and a place each) and the line being read.
        const std::size_t most = stub_heap_bytes() + names.size() * 36 + FILE_LINE_MAX_BYTES + 1024;
        CHECK(stub_heap_take_peak() <= most && most < viewBytes);
        CHECK(batch != nullptr);
        if (batch == nullptr)
        {
            continue;
        }
        CHECK_EQUAL(2000u, batch->count);
        bool inOrder = true;
        for (uint32_t i = 0; i < batch->count; ++i)
        {
            inOrder = inOrder && shown[i] == batch->saves[i].name && !batch->saves[i].selected;
        }
        CHECK(inOrder);
        const batch_save &first = batch->saves[0];
        CHECK_EQUAL(std::string("Game BLES00099"), std::string(first.title));
        CHECK_EQUAL(std::string("01/11/2026  12:00"), std::string(first.updated));
        CHECK_EQUAL(std::string("64 KB"), std::string(first.size));
        // The batch keeps four short texts a save: well under 100 bytes, sub-title and detail none.
        CHECK(stub_heap_bytes() < 2000u * (sizeof(batch_save) + 100));
        // Those are read when a row is focused, unescaped.
        std::string texts;
        CHECK(save_batch_read_texts(
            first.name, [](const char *subtitle, const char *detail, void *data)
            { *static_cast<std::string *>(data) = std::string(subtitle) + "|" + detail; }, &texts));
        CHECK_EQUAL(std::string("Sub\tBLES00099-SLOT19|Level 1\nGold \\ 2"), texts);
        save_batch_select_all(batch, 1);
        uint32_t kilobytes = 0;
        CHECK_EQUAL(2000u, save_batch_selected(batch, &kilobytes));
        CHECK_EQUAL(100u * 2048 + 1900u * 64, kilobytes);
        CHECK_EQUAL(1999u, save_batch_index(batch, "BLES00000-SLOT00"));
        save_batch_free(batch);
        CHECK(LeftNothing());
    }
    // A game's view takes room for its own saves, not for the index.
    files.Put(std::string(kLists) + "owns_select_d_BLES00042.xml",
              ViewFile("owns_select_d_BLES00042",
                       std::vector<std::string>(names.begin() + 42 * 20, names.begin() + 43 * 20)));
    stub_fs_set_read_cap(0);
    stub_heap_take_peak();
    save_batch *game = save_batch_of_view("owns_select_d_BLES00042");
    CHECK(stub_heap_take_peak() < 16 * 1024 && rowsBytes > 128 * 1024);
    CHECK(game != nullptr && game->count == 20);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(LeftNothing());
}

TEST(SelectionViewThatTheRowIndexDoesNotMatchIsRefused)
{
    const ConsoleFiles files;
    files.Put(kRows, SaveRecord("BLES00001-A", "A", "1 KB") +
                         SaveRecord("BLES00001-B", "B", "1 KB") +
                         SaveRecord("BLES00001-B", "B again", "1 KB"));
    const auto refused = [&files](const std::string &content)
    {
        files.Put(std::string(kLists) + "owns_select_t.xml", content);
        save_batch *batch = save_batch_of_view("owns_select_t");
        if (batch != nullptr)
        {
            save_batch_free(batch);
        }
        return batch == nullptr && LeftNothing();
    };
    files.Put(std::string(kLists) + "owns_select_d.xml",
              ViewFile("owns_select_d", {"BLES00001-A"}));
    save_batch *one = save_batch_of_view("owns_select_d");
    CHECK(one != nullptr && one->count == 1 && one->saves[0].kilobytes == 1);
    if (one != nullptr)
    {
        save_batch_free(one);
    }
    // A name the index lacks, one it has twice, one no save folder has, a name cut off, no names.
    CHECK(refused(ViewFile("owns_select_t", {"BLES00001-A", "BLES00001-C"})));
    CHECK(refused(ViewFile("owns_select_t", {"BLES00001-B"})));
    CHECK(refused(ViewFile("owns_select_t", {"BLES00001-A", "bles00001-a"})));
    CHECK(refused(ViewFile("owns_select_t", {"BLES00001-A"}) +
                  "<Pair key=\"Ps3SaveData:Common.fileName\"><String>BLES00001-A"));
    CHECK(refused(ViewFile("owns_select_t", {})));
    // A view with no file of its own.
    CHECK(save_batch_of_view("owns_select_t_BLES00009") == nullptr && LeftNothing());
}

TEST(SaveAndGameBatchesTakeOnlyTheirSavesSelected)
{
    const ConsoleFiles files;
    PutLargeLibrary(files);
    for (const std::size_t cap : {std::size_t(0), std::size_t(3)})
    {
        stub_fs_set_read_cap(cap);
        save_batch *save = save_batch_of_save("BLES00042-SLOT07");
        CHECK(save != nullptr && save->count == 1 && save->saves[0].selected &&
              std::strcmp(save->saves[0].name, "BLES00042-SLOT07") == 0);
        if (save != nullptr)
        {
            save_batch_free(save);
        }
        save_batch *game = save_batch_of_game("BLES00042");
        CHECK(game != nullptr && game->count == 20);
        if (game != nullptr)
        {
            uint32_t kilobytes = 0;
            CHECK_EQUAL(20u, save_batch_selected(game, &kilobytes));
            CHECK_EQUAL(2048u + 19u * 64, kilobytes);
            CHECK(std::strcmp(game->saves[19].name, "BLES00042-SLOT19") == 0);
            save_batch_free(game);
        }
    }
    CHECK(save_batch_of_save("BLES00042-NONE") == nullptr);
    CHECK(save_batch_of_game("BLUS00001") == nullptr);
    CHECK(LeftNothing());
}

TEST(RowIndexFindsTheOneRowOfATitleAndDescription)
{
    const ConsoleFiles files;
    PutLargeLibrary(files);
    for (const std::size_t cap : {std::size_t(0), std::size_t(5)})
    {
        stub_fs_set_read_cap(cap);
        // The description is escaped in the index; the XMB's has the line break itself.
        char *found =
            row_index_find("Game BLES00099", "Sub\tBLES00099-SLOT19\n01/11/2026", nullptr);
        CHECK(found != nullptr &&
              std::string(found).find("\tBLES00099-SLOT19\t") != std::string::npos);
        if (found != nullptr)
        {
            vsh_delete(found);
        }
        // A hundred game rows alike.
        found = row_index_find("Game", "info", nullptr);
        CHECK(found == nullptr);
    }
    files.Put(kRows, SaveRecord("BLES00001-A", "Same", "1 KB") +
                         SaveRecord("BLES00001-B", "Same", "1 KB"));
    // Two rows alike tell nothing apart.
    CHECK(row_index_find("Game BLES00001", "Same\n01/11/2026", nullptr) == nullptr);
    files.Put(kRows, "G\tg\tBLES00001\tOne\tOne info\t1\n");
    char *game = row_index_find("One", "One info", nullptr);
    CHECK(game != nullptr && std::string(game) == "G\tg\tBLES00001\tOne\tOne info\t1");
    if (game != nullptr)
    {
        vsh_delete(game);
    }
    CHECK(LeftNothing());
}

TEST(RowsAlikeAreToldApartByTheFocusedRowsKeyOrNotAtAll)
{
    const ConsoleFiles files;
    // Two saves of a game stored in the same minute with the same size show the same texts.
    const std::string line = "01/11/2026  12:00  1 KB";
    const auto record = [&](const std::string &key, const std::string &name)
    {
        return "S\t" + key + "\t" + name + "\tGame\t" + line +
               "\tSub\t01/11/2026  12:00\t1 KB\tD\tBLES00001\n";
    };
    files.Put(kRows, record("owns_save_0", "BLES00001-A") + record("owns_save_1", "BLES00001-B") +
                         record("owns_save_2", "BLES00001-C"));
    CHECK(row_index_find("Game", line.c_str(), nullptr) == nullptr);
    char *found = row_index_find("Game", line.c_str(), "owns_save_1");
    CHECK(found != nullptr && std::string(found).find("\tBLES00001-B\t") != std::string::npos);
    if (found != nullptr)
    {
        vsh_delete(found);
    }
    CHECK(row_index_find("Game", line.c_str(), "owns_save_9") == nullptr);
    // A key two rows share still tells nothing apart.
    files.Put(kRows, record("owns_save_0", "BLES00001-A") + record("owns_save_0", "BLES00001-B"));
    CHECK(row_index_find("Game", line.c_str(), "owns_save_0") == nullptr);
    files.Put(kRows, record("owns_save_0", "BLES00001-A"));
    found = row_index_find("Game", line.c_str(), nullptr);
    CHECK(found != nullptr);
    if (found != nullptr)
    {
        vsh_delete(found);
    }
    CHECK(LeftNothing());
}

TEST(ListRowKeyIsTheKeyAtTheRowsPlaceInItsViewOrInItsFoldersView)
{
    const ConsoleFiles files;
    const std::string saves = std::string(kLists) + "owns_saves.xml";
    const std::string games = std::string(kLists) + "owns_ga_tt.xml";
    files.Put(saves,
              "<XMBML version=\"1.0\">\n\t<View id=\"owns_saves_view\">\n\t\t<Attributes>\n"
              "\t\t\t<Table key=\"owns_game_0\">\n\t\t\t</Table>\n\t\t</Attributes>\n"
              "\t\t<Items>\n\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"owns_game_0\" "
              "attr=\"owns_game_0\" src=\"xmb://localhost" +
                  games + "#owns_game_0_view\"/>\n\t\t</Items>\n\t</View>\n</XMBML>\n");
    files.Put(games,
              "<XMBML version=\"1.0\">\n\t<View id=\"owns_game_9_view\">\n\t\t<Items>\n"
              "\t\t\t<Item class=\"c\" key=\"other\" attr=\"other\"/>\n\t\t</Items>\n"
              "\t</View>\n\t<View id=\"owns_game_0_view\">\n\t\t<Attributes>\n"
              "\t\t\t<Table key=\"owns_save_7\">\n\t\t\t</Table>\n\t\t</Attributes>\n"
              "\t\t<Items>\n\t\t\t<Item class=\"c\" key=\"owns_save_4\" attr=\"owns_save_4\"/>\n"
              "\t\t\t<Item class=\"c\" key=\"owns_save_7\" attr=\"owns_save_7\"/>\n"
              "\t\t</Items>\n\t</View>\n</XMBML>\n");
    char key[LIST_ROW_KEY_BYTES];
    const std::string folder = "xmb://localhost" + saves + "#owns_saves_view.owns_game_0";
    CHECK(list_row_key(folder.c_str(), 1, key) && std::string(key) == "owns_save_7");
    CHECK(list_row_key(folder.c_str(), 0, key) && std::string(key) == "owns_save_4");
    CHECK(!list_row_key(folder.c_str(), 2, key));
    CHECK(!list_row_key(folder.c_str(), -1, key));
    const std::string view = "xmb://localhost" + saves + "#owns_saves_view";
    CHECK(list_row_key(view.c_str(), 0, key) && std::string(key) == "owns_game_0");
    CHECK(!list_row_key(("xmb://localhost" + saves + "#owns_saves_view.owns_game_5").c_str(), 0,
                        key));
    CHECK(!list_row_key(("xmb://localhost" + saves + "#none").c_str(), 0, key));
    CHECK(!list_row_key("xcb://localhost/query?x", 0, key));
    // The rows a list has, as explore_plugin's list should have them.
    CHECK_EQUAL(2, list_row_count(folder.c_str()));
    CHECK_EQUAL(1, list_row_count(view.c_str()));
    CHECK_EQUAL(-1, list_row_count(("xmb://localhost" + saves + "#none").c_str()));
    CHECK(LeftNothing());
}

TEST(EverySaveInTheCloudIsReadOnceForAllTheSavesACopyAsksOf)
{
    const ConsoleFiles files;
    files.Put(kRows, "C\towns_cloud\t\t\t11.8 GB / 15 GB\nU\towns_upload\t\t\t\n"
                     "G\tg\tBLES00001\tOne\tOne info\t2\n" +
                         SaveRecord("BLES00001-A", "A", "1 KB") +
                         SaveRecord("BLES00001-B", "B", "2 KB") +
                         SaveRecord("bles00001-odd", "odd", "1 KB"));
    const int opens = stub_fs_opens();
    save_batch *cloud = save_batch_of_cloud();
    // The index is read twice, as every batch is (count, then copy), and never again after.
    const int read = stub_fs_opens() - opens;
    CHECK(cloud != nullptr && cloud->count == 2 && read == 2);
    for (const char *name : {"BLES00001-A", "BLES00001-B", "BLES00001-A", "BLES00002-X"})
    {
        save_batch_index(cloud, name);
    }
    CHECK_EQUAL(read, stub_fs_opens() - opens);
    CHECK(cloud != nullptr && save_batch_index(cloud, "BLES00001-B") < cloud->count &&
          save_batch_index(cloud, "BLES00002-X") == cloud->count &&
          save_batch_index(cloud, "bles00001-odd") == cloud->count);
    save_batch_free(cloud);
    // No save in the cloud is a batch without saves; an index that cannot be read is none, so that
    // no copy goes on without knowing what the cloud has.
    files.Put(kRows, "C\towns_cloud\t\t\t\n");
    save_batch *empty = save_batch_of_cloud();
    CHECK(empty != nullptr && empty->count == 0);
    save_batch_free(empty);
    std::remove((files.root + kRows).c_str());
    CHECK(save_batch_of_cloud() == nullptr);
    CHECK(stub_fs_open_files() == 0 && stub_heap_blocks() == 0);
}
