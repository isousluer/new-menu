// Runs the mod in a test process and lists the real "New" menu of the shell
// (the same COM object Explorer uses) before, while and after the mod is
// active. It adds test items to HKCU (".whnewtest", and a renamed ".bmp") and
// removes them again.
//
//   harness.exe              run the checks
//   harness.exe list         only list the New menu
#include "wh_stub.h"
#include MOD_SOURCE

#include <io.h>
#include <fcntl.h>

std::map<std::wstring, std::wstring>& StubStorage() {
    static std::map<std::wstring, std::wstring> m;
    return m;
}
std::map<std::wstring, std::wstring>& StubSettings() {
    static std::map<std::wstring, std::wstring> m;
    return m;
}

static const CLSID kClsidNewMenu = {
    0xD969A300, 0xE7FF, 0x11d0, {0xA9, 0x3B, 0x00, 0xA0, 0xC9, 0x0F, 0x27, 0x19}};

static std::vector<std::wstring> ListNewMenu() {
    std::vector<std::wstring> items;
    IContextMenu* cm = nullptr;
    if (FAILED(CoCreateInstance(kClsidNewMenu, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&cm)))) {
        wprintf(L"CoCreateInstance failed\n");
        return items;
    }
    WCHAR temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(temp);
    IShellExtInit* init = nullptr;
    if (SUCCEEDED(cm->QueryInterface(IID_PPV_ARGS(&init)))) {
        init->Initialize(pidl, nullptr, nullptr);
        init->Release();
    }
    HMENU menu = CreatePopupMenu();
    HRESULT hr = cm->QueryContextMenu(menu, 0, 1, 0x7FFF, CMF_NORMAL);
    if (FAILED(hr)) {
        wprintf(L"QueryContextMenu failed: 0x%08lx\n", hr);
    }
    IContextMenu2* cm2 = nullptr;
    cm->QueryInterface(IID_PPV_ARGS(&cm2));
    for (int i = 0; i < GetMenuItemCount(menu); i++) {
        MENUITEMINFOW mii = {sizeof(mii), MIIM_SUBMENU};
        GetMenuItemInfoW(menu, i, TRUE, &mii);
        if (!mii.hSubMenu) {
            continue;
        }
        if (cm2) {
            cm2->HandleMenuMsg(WM_INITMENUPOPUP, (WPARAM)mii.hSubMenu,
                               MAKELPARAM(i, FALSE));
        }
        HMENU sub = mii.hSubMenu;
        for (int j = 0; j < GetMenuItemCount(sub); j++) {
            WCHAR text[256] = L"";
            MENUITEMINFOW si = {sizeof(si), MIIM_STRING | MIIM_FTYPE};
            si.dwTypeData = text;
            si.cch = ARRAYSIZE(text);
            GetMenuItemInfoW(sub, j, TRUE, &si);
            items.push_back(si.fType & MFT_SEPARATOR ? L"----"
                                                     : MenuTextKey(text));
        }
    }
    if (cm2) {
        cm2->Release();
    }
    DestroyMenu(menu);
    CoTaskMemFree(pidl);
    cm->Release();
    return items;
}

static int g_failures = 0;

static void Print(PCWSTR title, const std::vector<std::wstring>& items) {
    wprintf(L"\n== %s (%zu)\n", title, items.size());
    for (const auto& s : items) {
        wprintf(L"   %s\n", s.c_str());
    }
}

static bool Contains(const std::vector<std::wstring>& items,
                     const std::wstring& text) {
    std::wstring key = MenuTextKey(text);
    return std::find(items.begin(), items.end(), key) != items.end();
}

static void Check(bool ok, const std::wstring& what) {
    wprintf(L"%s %s\n", ok ? L"[PASS]" : L"[FAIL]", what.c_str());
    if (!ok) {
        g_failures++;
    }
}

static bool UserKeyExists(const std::wstring& path) {
    return KeyExists(HKEY_CURRENT_USER, L"Software\\Classes\\" + path);
}

int wmain(int argc, wchar_t** argv) {
    _setmode(_fileno(stdout), _O_U8TEXT);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    if (argc > 1 && wcscmp(argv[1], L"list") == 0) {
        Print(L"New menu", ListNewMenu());
        return 0;
    }

    // The checks expect these built-in items in the menu.
    const std::wstring zipName = FriendlyTypeName(L".zip");
    const std::wstring txtName = FriendlyTypeName(L".txt");

    ClearNewMenuCache();
    auto baseline = ListNewMenu();
    Print(L"Before the mod", baseline);
    Check(Contains(baseline, zipName), L"menu has " + zipName + L" (.zip)");
    Check(Contains(baseline, txtName), L"menu has " + txtName + L" (.txt)");

    auto& s = StubSettings();
    s[L"items[0].key"] = L".zip";  // hidden through its ShellNew key
    s[L"items[0].show"] = L"0";
    s[L"items[1].key"] = L"txt";   // built-in without a key, hidden by name
    s[L"items[1].show"] = L"0";
    s[L"items[2].key"] = L"Folder";
    s[L"items[2].show"] = L"1";
    s[L"showUnlisted"] = L"1";
    s[L"newItems[0].extension"] = L".whnewtest";  // a new file type
    s[L"newItems[0].name"] = L"WH Test Item";
    // An existing file type, renamed through MenuText.
    SetRegString(L"Software\\Classes\\.whnewexist", nullptr, L"WhNewExist.File");
    SetRegString(L"Software\\Classes\\WhNewExist.File", nullptr,
                 L"WH Existing Type");
    s[L"newItems[1].extension"] = L".whnewexist";
    s[L"newItems[1].name"] = L"WH Renamed Existing";

    if (!Wh_ModInit()) {
        wprintf(L"Wh_ModInit failed\n");
        return 1;
    }
    Wh_ModAfterInit();
    auto active = ListNewMenu();
    Print(L"Mod active", active);
    Check(!Contains(active, zipName), L".zip is hidden");
    Check(!Contains(active, txtName), L".txt is hidden");
    Check(Contains(active, L"WH Test Item"), L"new file type is added");
    Check(Contains(active, L"WH Renamed Existing"), L"existing type is added with its new name");
    Check(active.size() == baseline.size(), L"two hidden, two added");
    Check(GetRegString(HKEY_CLASSES_ROOT, L".whnewtest", nullptr) == L"WindhawkNewMenu.whnewtest",
          L"file type registered for the new extension");
    Check(GetRegString(HKEY_CURRENT_USER, L"Software\\Classes\\WhNewExist.File",
                       nullptr) == L"WH Existing Type",
          L"existing file type keeps its name (renamed through MenuText)");
    HKEY child;
    Check(RegCreateKeyExW(HKEY_CURRENT_USER,
                          L"Software\\Classes\\.whnewtest\\ShellNew\\x", 0,
                          nullptr, 0, KEY_WRITE, nullptr, &child,
                          nullptr) == ERROR_CHILD_MUST_BE_VOLATILE &&
              IsOwnShellNewKey(L".whnewtest"),
          L"added ShellNew key is volatile and marked as the mod's");

    s[L"showUnlisted"] = L"0";
    Wh_ModSettingsChanged();
    auto onlyListed = ListNewMenu();
    Print(L"Only listed items", onlyListed);
    Check(onlyListed.size() == 4, L"only Folder, separator and the two added items");

    // A program registers its own file type for the extension afterwards.
    s[L"showUnlisted"] = L"1";
    SetRegString(L"Software\\Classes\\WhOther.File", nullptr, L"WH Other Type");
    SetRegString(L"Software\\Classes\\.whnewtest", nullptr, L"WhOther.File");
    Wh_ModSettingsChanged();
    Check(GetRegString(HKEY_CURRENT_USER, L"Software\\Classes\\.whnewtest",
                       nullptr) == L"WhOther.File" &&
              !UserKeyExists(L"WindhawkNewMenu.whnewtest"),
          L"the mod lets go of its file type when a program registers one");
    Check(Contains(ListNewMenu(), L"WH Test Item"),
          L"the item still shows, named through MenuText");

    // Remove the first item; the list now only has the existing type.
    s[L"newItems[0].extension"] = L".whnewexist";
    s[L"newItems[0].name"] = L"WH Renamed Existing";
    s[L"newItems[1].extension"] = L"";
    Wh_ModSettingsChanged();
    auto removed = ListNewMenu();
    Check(!Contains(removed, L"WH Test Item") &&
              Contains(removed, L"WH Renamed Existing"),
          L"removed item is gone, the other one stays");
    Check(!UserKeyExists(L".whnewtest\\ShellNew") &&
              !UserKeyExists(L"WindhawkNewMenu.whnewtest") &&
              GetRegString(HKEY_CURRENT_USER, L"Software\\Classes\\.whnewtest",
                           nullptr) == L"WhOther.File",
          L"keys of the removed item are deleted, the program's file type stays");
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\WhOther.File");
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\.whnewtest");

    s[L"newItems[0].extension"] = L".whnewtest";
    s[L"newItems[0].name"] = L"WH Test Item";
    s[L"newItems[1].extension"] = L".whnewexist";
    Wh_ModSettingsChanged();
    Wh_ModUninit();
    StubRemoveHooks();
    auto after = ListNewMenu();
    Print(L"After the mod", after);
    Check(after == baseline, L"menu is back to the original");
    Check(!UserKeyExists(L".whnewtest") && !UserKeyExists(L"WindhawkNewMenu.whnewtest") &&
              !UserKeyExists(L".whnewexist\\ShellNew") &&
              GetRegString(HKEY_CURRENT_USER, L"Software\\Classes\\.whnewexist",
                           nullptr) == L"WhNewExist.File",
          L"no registry keys left, the existing type is untouched");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\.whnewexist");
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\.whnewexist");
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Classes\\WhNewExist.File");

    wprintf(L"\n%s\n", g_failures ? L"FAILED" : L"ALL PASSED");
    CoUninitialize();
    return g_failures ? 1 : 0;
}
