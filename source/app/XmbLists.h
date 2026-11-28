// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/CloudSaveText.h"
#include "sync/LocalStorage.h"
#include "sync/SaveBrowser.h"

#include <string>
#include <vector>

/** Where the XMB finds the app's lists, and how its rows start the app. */
struct XmbPlace
{
    /** The folder of the list files, ending in a slash. */
    std::string directory;
    /** The folder of the rows' webMAN scripts, ending in a slash. */
    std::string scriptDirectory;
    /** The file a row's script writes its action to before it starts the app. */
    std::string actionFile;
    /** The file a row's script writes to have the launcher plugin start the app. */
    std::string launchRequest;
};

/** A save as the XMB lists it, like the Saved Data Utility. */
struct XmbSave
{
    /** The save folder's name, which a row's action names. */
    std::string name;
    /** The game's title. */
    std::string title;
    /** The save's subtitle; its folder's name when it has none. */
    std::string subtitle;
    /** The row's description: when the save was stored, two spaces, and its size. */
    std::string info;
    /** When the save was stored, as the console shows dates. */
    std::string updated;
    /** The save's size, as the console shows it. */
    std::string size;
    /** What the game says of the save, without the line breaks it may end with. */
    std::string detail;
    /** When the save was stored, as Drive gives it, which sorts as text does. */
    std::string modified;
    /** The game's ID. */
    std::string titleId;
    /** The save's own icon; empty when the console has none of it to show. */
    std::string icon;
    /** Whether the console has the cloud's copy. */
    bool downloaded;
};

/** A game as the XMB lists it: a folder of its saves. */
struct XmbGame
{
    /** The game's title. */
    std::string title;
    /** The game's ID. */
    std::string titleId;
    /** Its saves, the one stored last first. */
    std::vector<XmbSave> saves;
};

/** The order the XMB lists the saves in the cloud in. */
enum class XmbSort
{
    DateNewest,
    /** By the game's title, then the save's subtitle. */
    Title,
};

/** Whether the XMB lists the saves in the cloud in a folder per game, or all in one list. */
enum class XmbGroup
{
    ByTitle,
    All,
};

/** How the XMB lists the saves in the cloud, as the user chose it on the XMB. */
struct XmbView
{
    XmbSort sort;
    XmbGroup group;
};

/**
 * Reads the view the launcher plugin keeps, in the app's folder as xmbViewFile: two letters, the
 * sort's (d newest first, t title) and the group's (t by title, a all).
 * @param text the file's content; a line end after the letters is allowed
 * @return the view; newest first by title when the text is no two letters, as before the user
 *         chose one. A letter that is none of its kind's, as of a sort no longer offered, gives
 *         way to that default, and the other letter is kept.
 */
XmbView ParseXmbView(const std::string &text);

/**
 * The list file of the menu, which opens the saves in the cloud in a view, named as long as
 * xmbMenuFile: the launcher plugin switches views by changing the name in the XMB's stored address,
 * and the XMB keeps each file it read by its name, so each view needs a file of its own.
 * @return such as "owns_m_dt.xml"
 */
std::string XmbMenuVariant(const XmbView &view);

/**
 * The list file of the saves in the cloud in a view, as long as xmbSavesFile.
 * @return such as "owns_sa_dt.xml"
 */
std::string XmbSavesVariant(const XmbView &view);

/**
 * The list file of each game's saves in an order, as long as xmbGamesFile: only the saves in a
 * folder per game need it, so its group letter is always that one's, such as "owns_ga_dt.xml".
 */
std::string XmbGamesVariant(XmbSort sort);

/**
 * The view that lists saves to choose several from, in a sort, which its own list file holds,
 * named after it with ".xml".
 * @param titleId the game whose saves it lists; empty for the saves of every game
 * @return such as "owns_select_d", or "owns_select_d_BLES00001" for a game's
 */
std::string XmbSelectView(XmbSort sort, const std::string &titleId = std::string());

/**
 * What a row of the XMB starts: a webMAN script that writes the row's action to the action file
 * and asks the launcher plugin to start the app. webMAN runs scripts in its user mode, where its
 * web commands write no files.
 */
struct XmbScript
{
    /** The row's key, which names the script. */
    std::string key;
    /** The action, as the action file holds it. */
    std::string action;
};

/** A file of the lists in XmbPlace::directory. */
struct XmbFile
{
    std::string name;
    std::string content;
};

// How a row's script is named in XmbPlace::scriptDirectory, after the row's key.
const char xmbScriptSuffix[] = ".bat";

// The list files' names in XmbPlace::directory. Each level of folders is a file of its own, as
// the XMB opens a folder only from a file other than the one that lists it. These hold the view
// the user chose last, which the XMB opens after the console starts.
const char xmbFolderFile[] = "owns_folder.xml";
const char xmbMenuFile[] = "owns_menu.xml";
const char xmbSavesFile[] = "owns_saves.xml";
const char xmbGamesFile[] = "owns_games.xml";
// The saves to choose several from, which only the save menu's selection page opens, in the
// system's list dialog, are in files of their own: a view of all saves and one of each game's, in
// every sort, a file each (XmbSelectView). Their rows are of the Saved Data Utility's own class,
// for the wide row with the save's subtitle. On the XMB itself that class would open the system's
// own options menu for a save that is not the console's, so no other file may list it.

/**
 * The rows' index in XmbPlace::directory, from which the launcher plugin tells what a focused row
 * is by its title and description, and shows what the row has no room for. A line per row, its
 * fields separated by tabs; a backslash, a tab and a line break in a field are written as "\\",
 * "\t" and "\n". The saves in the cloud's row and the row that copies the console's saves to the
 * cloud come first, when they are listed, then each game's folder before its saves:
 *   C, key, (empty), (empty), description
 *   U, key, (empty), (empty), (empty)
 *   G, key, game ID, title, description, number of saves
 *   S, key, save folder's name, title, description, subtitle, stored, size, detail, game ID
 * The title and the description are the row's own, so they match what the XMB shows; the C and U
 * rows are found by their keys: U has the system's title, in the console's language.
 */
const char xmbRowsFile[] = "owns_rows.txt";

// The view the launcher plugin keeps in the app's folder, which ParseXmbView() reads.
const char xmbViewFile[] = "xmb_view.txt";

/** The list files and the rows' scripts. */
struct XmbLists
{
    /**
     * Every file of XmbPlace::directory: the lists of every view, the saves to choose several
     * from, and the rows' index.
     */
    std::vector<XmbFile> files;
    /** Each row's script by its name in XmbPlace::scriptDirectory, with the action it leaves. */
    std::vector<XmbScript> scripts;
};

/**
 * The files of older lists that these lists no longer have: a selection view of a game gone from
 * the cloud, the one file of every selection view that came before, or a view of a sort the lists
 * no longer offer. Only names the lists make are ever counted, so nothing else in
 * XmbPlace::directory is touched.
 * @param present the files in XmbPlace::directory
 */
std::vector<std::string> StaleXmbFiles(const std::vector<std::string> &present,
                                       const XmbLists &lists);

// What a row asks the app to do, as the action file holds it.
const char xmbSync[] = "sync";
const char xmbUsbImport[] = "usb";
const char xmbSignIn[] = "signin";
const char xmbSignOut[] = "signout";
// What the plugin's pages ask of saves, as plugin/menu/source/app_action.h writes it: this first
// line, then a save's name a line. A copy's first line ends in where the saves go: a user's 8
// digits or a USB device's 3. A delete comes once the user confirmed it there, of one save, of a
// game folder's saves or of those picked in Delete Multiple. An upload names the logged-in user's
// own saves the user picked and confirmed there, to go to the cloud; a name marked with
// xmbOverwriteMark is one whose save of the same name there the user chose to replace.
const char xmbCopyToUser[] = "copy:user:";
const char xmbCopyToUsb[] = "copy:usb:";
const char xmbDeleteSaves[] = "delete";
const char xmbUploadSaves[] = "upload";
const char xmbOverwriteMark = '+';

/**
 * The XMB's lists in every view. Each row that acts starts a webMAN script, which leaves its
 * action for the app and asks the launcher plugin to start it; the XMB cannot start the app by
 * itself. Without webMAN the rows that act give way to a row that says so. The saves in the cloud
 * come before the rows that act; a save's row starts nothing, as its options menu acts on it, and
 * has the same key in every view, so a view can change without the app.
 * @param place where the lists are, and how the app is started
 * @param signedIn whether the user is signed in; without it only the sign-in row is listed
 * @param webman whether webMAN MOD is there to run the rows' scripts
 * @param freeSpace the Google storage's free space and size (ShownFreeSpace), shown under the saves
 *        in the cloud and on their Information; empty when not known
 * @param games the games in the cloud by title, with their saves newest first
 * @param chosen the view the user chose last, which the files of the lists' own names hold
 * @param account the signed-in Google account as the app's folder row shows it under its title
 *        (ShownAccount); empty, as signed out, for none
 * @return the files' content
 */
XmbLists MakeXmbLists(const XmbPlace &place, bool signedIn, bool webman,
                      const std::string &freeSpace, const std::vector<XmbGame> &games,
                      const XmbView &chosen, const std::string &account = std::string());

/**
 * A row's webMAN script.
 * @param place where the action file and the launch request are
 * @param script the row's script
 * @return the script: it writes the row's action to the action file anew, so that the file is as
 *         old as the row's choice, then the launch request
 */
std::string XmbScriptText(const XmbPlace &place, const XmbScript &script);

/**
 * The line of category_game.xml that puts the app's folder in the XMB's Game column.
 * @param place where the lists are
 * @return the line, without its indentation
 */
std::string XmbCategoryEntry(const XmbPlace &place);

/**
 * Puts the app's folder in category_game.xml, after the Saved Data Utility for PS3 saves in
 * every view that lists it, or first in the Game column's own view when none does; the file's own
 * line ends are kept.
 * @param category the file's content; changed in place
 * @param entry the line XmbCategoryEntry() gives
 * @return false when the folder is in it already, or the file has no place for it
 */
bool AddXmbCategoryEntry(std::string &category, const std::string &entry);

/**
 * The games in the cloud as the XMB lists them, with each game's saves, newest first. A save the
 * console has the cloud's copy of shows its own icon.
 * @param browser the saves in the cloud, listed already
 * @param storage the console's hard disk
 * @param savedata the user's savedata directory
 * @param style how the console shows dates
 * @return the games
 */
std::vector<XmbGame> XmbGames(SaveBrowser &browser, const LocalStorage &storage,
                              const std::string &savedata, const DateStyle &style);
