<h1 align="center">New Menu</h1>

<p align="center">
  A <a href="https://windhawk.net">Windhawk</a> mod that cleans up the <b>New</b> submenu of the Explorer context menu: hide the items you never use, and add your own.
</p>

Over time, the **New** menu (right-click on the desktop or in a folder →
**New**) fills up with entries from Office, Google Drive, AutoHotkey and other
programs. Windows has no setting to change it. This mod gives you one: a list
in the Windhawk settings where each item can be shown or hidden, and a list of
items to add, such as a Markdown or Python file.

## Features

| | |
|---|---|
| **Show or hide items** | Each item has a Show switch. Hidden items are hidden without changing or deleting anything in the registry. |
| **Keep only what you list** | Turn off "Show items that are not in the list" and new programs can no longer add entries. |
| **Add items** | Add an entry for any extension, with its own name, an optional template file and an optional icon. |
| **Built-in items too** | Items such as Windows 11's Text Document, which have no registry entry, are hidden as well. |
| **Clean removal** | Added items are removed when you remove them from the settings or disable the mod. Your own registry entries are never touched. |

## Installation

1. Install [Windhawk](https://windhawk.net).
2. In Windhawk, choose **Create a new mod**, replace the code with the content
   of [`new-menu.wh.cpp`](new-menu.wh.cpp), then choose **Compile mod** and
   **Exit editing mode**.
3. Open the mod's **Settings** tab.

## Settings

- **Items of the New menu:** each entry has a key, the extension the item
  creates (for example `.docx`), and a Show switch. Use `Folder` for the
  Folder item and `.lnk` for Shortcut. To find the keys of the items in your
  menu, set logging to verbose in the mod's Advanced tab, then open the New
  menu: the log lists each item, for example `New menu item: .gdoc (shown)`.
- **Show items that are not in the list:** what happens to items that have no
  entry in the list.
- **Add items:** the extension, the name in the menu, a template file to copy
  (or empty for an empty file) and an icon.

## How it works

- Explorer builds the New menu from the `ShellNew` keys in
  `HKEY_CLASSES_ROOT`. The mod hooks the registry functions in `explorer.exe`
  (`NtOpenKey`, `NtOpenKeyEx`) and reports the `ShellNew` key of a hidden item
  as missing. Nothing in the registry changes.
- Some built-in items have no `ShellNew` key. The mod removes them from the
  menu by their name when Explorer inserts them (`InsertMenuItemW`).
- Added items are real `ShellNew` keys in `HKEY_CURRENT_USER\Software\Classes`,
  so they also show in the New menu of Open and Save dialogs. An extension
  that has no file type gets one, `WindhawkNewMenu.ext`, named after the item;
  the mod lets it go the next time Explorer starts (or the settings change)
  after a program registered its own. A custom name for an existing file type
  is stored as `MenuText`, which only Explorer can read with the mod active
  (`SHLoadIndirectString`), so such an item doesn't show in other programs'
  dialogs.
- The mod keeps no list of what it wrote: its keys are marked in your own
  registry, so several Windows users don't affect each other. The `ShellNew`
  keys and the mod's file types are volatile. If Explorer crashes and the mod
  can't remove them, Windows removes them when you sign out; only the default
  value of `.ext` (`WindhawkNewMenu.ext`), and the `.ext` key if the mod
  created it, can remain.
- Explorer caches the list of items. The mod clears the cache when it starts,
  when the settings change and when it stops.

## Development

`tools/test-harness` builds the mod like Windhawk does and runs it in a test
process against the shell's real New menu (the same COM object Explorer
uses). It hides `.zip` and `.txt`, adds two test items, checks the menu at
each step and checks that no registry keys are left:

```powershell
.\tools\test-harness\build.ps1 -Run
```

## License

[MIT](LICENSE)
