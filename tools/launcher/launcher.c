/* TokyoJungle.exe -- launcher with a settings screen (Windows, and SteamOS via Proton).
 *
 * A dark window with the game's own art (PIC1.PNG from the player's game folder) where
 * the player picks the resolution (1280x720 or 2560x1440) and window/full screen and can
 * open the saves and logs folders. It remembers the choice in launcher.ini, then does
 * what `scripts\launch_tokyojungle.ps1 -Run -Recommended` does without PowerShell: sets
 * the same environment, starts the recompiled game and waits for it (so Steam sees the
 * game as running until it closes).
 *
 * Folder layout, relative to this launcher:
 *   NPUA80523\                  extracted game (USRDIR, PARAM.SFO, PIC1.PNG)
 *   engine\  or build\tokyojungle\
 *       tokyojungle.exe  or build-clang\tokyojungle.exe (+ ffmpeg.exe for movies)
 *       input\EBOOT.ELF, input\PARAM.SFO, controls.ini, savedata\
 *   logs\                        created; stdout.log / stderr.log
 *   launcher.ini                 created; the saved choice
 *
 * Command line: -play starts with the saved choice without the window,
 * -2k forces 2560x1440, -4k forces 3840x2160 full screen (on a 4K monitor),
 * -fullscreen forces full screen. Holding Shift while
 * starting shows the window even when "start directly" was ticked.
 *
 * For RecompLauncher (recomplauncher.json), only used when passed:
 *   --game <folder>   the extracted game folder, anywhere (instead of [paths] game=)
 *   --prepare         runs BUILD.bat on that folder with no window and passes its
 *                     "progress 0.4 Text" lines through on stdout
 */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <wincodec.h>
#include <stdlib.h>
#include <wchar.h>

#define MAXP 1024

enum { ID_RES_720 = 101, ID_RES_2K, ID_RES_4K, ID_WINDOWED, ID_FULLSCREEN, ID_LANG, ID_FPS,
       ID_SKIP, ID_SAVES, ID_LOGS, ID_QUIT, ID_PLAY, ID_LAST };

typedef struct {
    int scale;       /* 1: 1280x720, 2: 2560x1440, 3: 3840x2160 (full screen on a 4K monitor) */
    int fullscreen;  /* 0: window, 1: borderless full screen */
    int skip;        /* 1: start directly next time */
    int show_fps;    /* 1: FPS counter in the game ([game] show_fps; F2 in game saves it too) */
    int language;    /* PS3 system language (CELL_SYSUTIL_LANG_*), -1: not chosen yet */
} Settings;

/* The game's language folders (USRDIR\data\lang\<code>, named after the text files inside:
 * IT holds clg_txtITA.pac) and the PS3 system language that makes the game pick each one.
 * The launcher lists only the folders the player's copy has. */
typedef struct { const wchar_t* code; const wchar_t* name; int ps3; WORD win; } Language;
static const Language g_all_langs[] = {
    { L"EN", L"English",                 1,  LANG_ENGLISH },    /* North America */
    { L"UK", L"English",                 18, LANG_ENGLISH },    /* Europe */
    { L"FR", L"Fran\x00E7" L"ais",       2,  LANG_FRENCH },
    { L"FC", L"Fran\x00E7" L"ais",       2,  LANG_FRENCH },     /* French (Canada) */
    { L"GE", L"Deutsch",                 4,  LANG_GERMAN },
    { L"IT", L"Italiano",                5,  LANG_ITALIAN },
    { L"SP", L"Espa\x00F1" L"ol",        3,  LANG_SPANISH },
    { L"SU", L"Espa\x00F1" L"ol",        3,  LANG_SPANISH },    /* Latin American */
    { L"DU", L"Nederlands",              6,  LANG_DUTCH },
    { L"PR", L"Portugu\x00EA" L"s",      7,  LANG_PORTUGUESE },
    { L"PU", L"Portugu\x00EA" L"s",      17, LANG_PORTUGUESE }, /* Brazilian */
    { L"RU", L"\x0420\x0443\x0441\x0441\x043A\x0438\x0439", 8, LANG_RUSSIAN },
    { L"FI", L"Suomi",                   12, LANG_FINNISH },
    { L"SW", L"Svenska",                 13, LANG_SWEDISH },
    { L"DA", L"Dansk",                   14, LANG_DANISH },
    { L"NO", L"Norsk",                   15, LANG_NORWEGIAN },
    { L"PO", L"Polski",                  16, LANG_POLISH },
};
#define MAX_LANGS (sizeof g_all_langs / sizeof g_all_langs[0])
static const Language* g_langs[MAX_LANGS];  /* the ones in the game folder */
static int g_lang_count;

static wchar_t g_base[MAXP];
static wchar_t g_ini[MAXP];
static wchar_t g_saves[MAXP];
static wchar_t g_logs[MAXP];
static wchar_t g_art[MAXP];   /* the game's PIC1.PNG */
static Settings g_settings;
static int g_play;

static int exists(const wchar_t* p) {
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

static void join(wchar_t* out, const wchar_t* a, const wchar_t* b) {
    swprintf(out, MAXP, L"%ls\\%ls", a, b);
}

static int is_absolute(const wchar_t* p) {
    return (p[0] && p[1] == L':') || (p[0] == L'\\' && p[1] == L'\\');
}

static void strip_trailing_slashes(wchar_t* p) {
    size_t n = wcslen(p);
    while (n > 3 && (p[n - 1] == L'\\' || p[n - 1] == L'/')) p[--n] = 0;
}

static int fail(const wchar_t* msg, const wchar_t* path) {
    wchar_t text[2 * MAXP];
    swprintf(text, 2 * MAXP, L"%ls\n\n%ls", msg, path ? path : L"");
    MessageBoxW(NULL, text, L"Tokyo Jungle", MB_OK | MB_ICONERROR);
    return 1;
}

static void open_folder(const wchar_t* dir) {
    CreateDirectoryW(dir, NULL);
    ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
}

static void load_settings(void) {
    /* scale=1..3; older launcher.ini files have resolution_2k=0/1 instead. */
    const int old_2k = GetPrivateProfileIntW(L"video", L"resolution_2k", 0, g_ini) != 0;
    g_settings.scale = GetPrivateProfileIntW(L"video", L"scale", old_2k ? 2 : 1, g_ini);
    if (g_settings.scale < 1 || g_settings.scale > 3) g_settings.scale = 1;
    g_settings.fullscreen = GetPrivateProfileIntW(L"video", L"fullscreen", 0, g_ini) != 0;
    g_settings.skip = GetPrivateProfileIntW(L"launcher", L"dont_ask", 0, g_ini) != 0;
    g_settings.language = GetPrivateProfileIntW(L"game", L"language", -1, g_ini);
    g_settings.show_fps = GetPrivateProfileIntW(L"game", L"show_fps", 0, g_ini) != 0;
}

static void save_settings(void) {
    const wchar_t* scales[] = { L"1", L"2", L"3" };
    WritePrivateProfileStringW(L"video", L"scale", scales[g_settings.scale - 1], g_ini);
    WritePrivateProfileStringW(L"video", L"resolution_2k", NULL, g_ini);  /* replaced by scale */
    WritePrivateProfileStringW(L"video", L"fullscreen", g_settings.fullscreen ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"launcher", L"dont_ask", g_settings.skip ? L"1" : L"0", g_ini);
    WritePrivateProfileStringW(L"game", L"show_fps", g_settings.show_fps ? L"1" : L"0", g_ini);
    if (g_settings.language >= 0) {
        wchar_t v[8];
        swprintf(v, 8, L"%d", g_settings.language);
        WritePrivateProfileStringW(L"game", L"language", v, g_ini);
    }
}

static int lang_index(void) {
    for (int i = 0; i < g_lang_count; i++)
        if (g_langs[i]->ps3 == g_settings.language) return i;
    return -1;
}

/* Lists the language folders of the game and makes sure a listed one is chosen: the saved
 * one, else Windows' display language, else English, else the first. */
static void find_languages(const wchar_t* game) {
    wchar_t dir[MAXP];
    g_lang_count = 0;
    for (size_t i = 0; i < MAX_LANGS; i++) {
        swprintf(dir, MAXP, L"%ls\\USRDIR\\data\\lang\\%ls", game, g_all_langs[i].code);
        if (exists(dir)) g_langs[g_lang_count++] = &g_all_langs[i];
    }
    if (!g_lang_count || lang_index() >= 0) return;
    const WORD ui = PRIMARYLANGID(GetUserDefaultUILanguage());
    const Language* pick = g_langs[0];
    for (int i = g_lang_count - 1; i >= 0; i--)
        if (g_langs[i]->win == LANG_ENGLISH) pick = g_langs[i];
    for (int i = 0; i < g_lang_count; i++)
        if (g_langs[i]->win == ui) { pick = g_langs[i]; break; }
    g_settings.language = pick->ps3;
}

static void step_language(int dir) {
    if (g_lang_count < 2) return;
    int i = lang_index();
    i = ((i < 0 ? 0 : i) + dir + g_lang_count) % g_lang_count;
    g_settings.language = g_langs[i]->ps3;
}

/* ---- settings window ---------------------------------------------------- */

#define C_BG          RGB(0x14, 0x16, 0x19)
#define C_PANEL       RGB(0x25, 0x28, 0x2e)
#define C_PANEL_HOT   RGB(0x31, 0x35, 0x3d)
#define C_TEXT        RGB(0xec, 0xee, 0xf0)
#define C_DIM         RGB(0x96, 0x9d, 0xa7)
#define C_ACCENT      RGB(0x86, 0xb8, 0x3c)
#define C_ACCENT_HOT  RGB(0x9b, 0xcc, 0x50)
#define C_ON_ACCENT   RGB(0x0f, 0x14, 0x0a)

static int g_dpi = 96;
#define S(x) MulDiv((x), g_dpi, 96)

/* Layout in 96-DPI pixels. */
enum { WIN_W = 560, MARGIN = 28, BANNER_H = 200, GAP = 10, TOGGLE_H = 38, BUTTON_H = 40,
       LABEL_H = 22, RES_HINT_H = 40, DISPLAY_HINT_H = 20, LANG_HINT_H = 20, SKIP_H = 28 };

static HFONT g_f_title, g_f_sub, g_f_label, g_f_button, g_f_play, g_f_hint, g_f_arrow;
static HBRUSH g_bg;
static HBITMAP g_banner;
static HWND g_hot;   /* button under the mouse */
static int g_y_res, g_y_display, g_y_lang;

static const wchar_t* const g_names[ID_LAST - ID_RES_720] = {
    L"1280 \x00D7 720", L"2560 \x00D7 1440", L"3840 \x00D7 2160", L"Window", L"Full screen", L"Language",
    L"Show the FPS counter (F2 in the game changes it too)",
    L"Start the game directly next time (hold Shift to see this window)",
    L"Saves", L"Logs", L"Quit", L"Play",
};

static HFONT font(int px, int weight, const wchar_t* face) {
    return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

/* 3840x2160 needs full screen on a monitor with at least that many real pixels: the game's
 * renderer has no downscale for smaller ones (patches/ps3recomp/tj-render-4k.patch). */
static int g_4k_ok;
static int monitor_fits_4k(void) {
    DEVMODEW dm;
    memset(&dm, 0, sizeof dm);
    dm.dmSize = sizeof dm;
    return EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &dm) &&
           dm.dmPelsWidth >= 3840 && dm.dmPelsHeight >= 2160;
}

static int is_on(int id) {
    switch (id) {
    case ID_RES_720:    return g_settings.scale == 1;
    case ID_RES_2K:     return g_settings.scale == 2;
    case ID_RES_4K:     return g_settings.scale == 3;
    case ID_WINDOWED:   return !g_settings.fullscreen;
    case ID_FULLSCREEN: return g_settings.fullscreen;
    case ID_SKIP:       return g_settings.skip;
    case ID_FPS:        return g_settings.show_fps;
    }
    return 0;
}

/* Screen readers read a button's window text: say which choice is on. */
static void refresh_choices(HWND hwnd) {
    for (int id = ID_RES_720; id <= ID_SKIP; id++) {
        wchar_t text[160];
        HWND b = GetDlgItem(hwnd, id);
        if (!b) continue;  /* no language button when the copy has one language */
        if (id == ID_LANG) {
            const int i = lang_index();
            swprintf(text, 160, L"Language: %ls", i >= 0 ? g_langs[i]->name : L"");
        } else {
            const wchar_t* state = id == ID_SKIP || id == ID_FPS ? (is_on(id) ? L", on" : L", off")
                                                 : (is_on(id) ? L", selected" : L"");
            swprintf(text, 160, L"%ls%ls", g_names[id - ID_RES_720], state);
        }
        SetWindowTextW(b, text);
        InvalidateRect(b, NULL, FALSE);
    }
}

/* PIC1.PNG scaled to cover w x h, with the bottom faded into the background so the
 * title reads on it. NULL when the game has no PIC1.PNG or it can't be decoded. */
static HBITMAP load_banner(const wchar_t* png, int w, int h) {
    HBITMAP result = NULL;
    IWICImagingFactory* f = NULL;
    IWICBitmapDecoder* dec = NULL;
    IWICBitmapFrameDecode* frame = NULL;
    IWICBitmapScaler* scaler = NULL;
    IWICFormatConverter* conv = NULL;
    UINT iw = 0, ih = 0;
    if (!exists(png) ||
        FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IWICImagingFactory, (void**)&f)))
        return NULL;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(f, png, NULL, GENERIC_READ,
                      WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &frame)) &&
        SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &iw, &ih)) && iw && ih) {
        UINT sw = (UINT)w, sh = (UINT)((double)ih * w / iw);
        if (sh < (UINT)h) { sh = (UINT)h; sw = (UINT)((double)iw * h / ih); }
        BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB } };
        BYTE* bits = NULL;
        HBITMAP dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
        /* Keep the lower part of the picture: the wolves on the roof. */
        WICRect r = { (INT)(sw - w) / 2, (INT)(sh - h) * 3 / 4, w, h };
        if (dib &&
            SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(f, &scaler)) &&
            SUCCEEDED(IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource*)frame, sw, sh,
                                                  WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &conv)) &&
            SUCCEEDED(IWICFormatConverter_Initialize(conv, (IWICBitmapSource*)scaler,
                          &GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone, NULL, 0,
                          WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(IWICFormatConverter_CopyPixels(conv, &r, (UINT)w * 4, (UINT)(w * h * 4), bits))) {
            const int fade_from = h / 2;
            for (int y = fade_from; y < h; y++) {
                const int t = 256 * (y - fade_from) / (h - fade_from);  /* 0..256 */
                const int k = t * t / 256;                             /* ease in */
                BYTE* p = bits + (size_t)y * w * 4;
                for (int x = 0; x < w; x++, p += 4) {
                    p[0] = (BYTE)((p[0] * (256 - k) + GetBValue(C_BG) * k) >> 8);
                    p[1] = (BYTE)((p[1] * (256 - k) + GetGValue(C_BG) * k) >> 8);
                    p[2] = (BYTE)((p[2] * (256 - k) + GetRValue(C_BG) * k) >> 8);
                }
            }
            result = dib;
            dib = NULL;
        }
        if (dib) DeleteObject(dib);
    }
    if (conv) IWICFormatConverter_Release(conv);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (dec) IWICBitmapDecoder_Release(dec);
    IWICImagingFactory_Release(f);
    return result;
}

static void text_at(HDC dc, HFONT f, COLORREF c, int x, int y, int w, int h, const wchar_t* s, UINT fmt) {
    RECT r = { x, y, x + w, y + h };
    SelectObject(dc, f);
    SetTextColor(dc, c);
    DrawTextW(dc, s, -1, &r, fmt | DT_NOPREFIX);
}

static void paint(HWND hwnd, HDC dc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP mb = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, mb);
    FillRect(mem, &rc, g_bg);
    if (g_banner) {
        HDC bd = CreateCompatibleDC(dc);
        HGDIOBJ ob = SelectObject(bd, g_banner);
        BitBlt(mem, 0, 0, rc.right, S(BANNER_H), bd, 0, 0, SRCCOPY);
        SelectObject(bd, ob);
        DeleteDC(bd);
    }
    SetBkMode(mem, TRANSPARENT);
    const int m = S(MARGIN), w = rc.right - 2 * m;
    const int ty = S(BANNER_H) - S(88);
    text_at(mem, g_f_title, RGB(0, 0, 0), m + S(2), ty + S(2), w, S(56), L"TOKYO JUNGLE", DT_LEFT | DT_SINGLELINE);
    text_at(mem, g_f_title, C_TEXT, m, ty, w, S(56), L"TOKYO JUNGLE", DT_LEFT | DT_SINGLELINE);
    text_at(mem, g_f_sub, C_DIM, m, ty + S(52), w, S(24), L"Recompiled for PC", DT_LEFT | DT_SINGLELINE);

    text_at(mem, g_f_label, C_DIM, m, g_y_res, w, S(18), L"RESOLUTION", DT_LEFT | DT_SINGLELINE);
    text_at(mem, g_f_hint, C_DIM, m, g_y_res + S(LABEL_H + TOGGLE_H + 8), w, S(RES_HINT_H),
            g_4k_ok ? L"1280 \x00D7 720 is the PS3's own and lighter. The others are sharper; "
                      L"3840 \x00D7 2160 plays full screen."
                    : L"1280 \x00D7 720 is the PS3's own and lighter. 2560 \x00D7 1440 is sharper; "
                      L"on a 1080p screen it works as supersampling.", DT_LEFT | DT_WORDBREAK);
    text_at(mem, g_f_label, C_DIM, m, g_y_display, w, S(18), L"DISPLAY", DT_LEFT | DT_SINGLELINE);
    text_at(mem, g_f_hint, C_DIM, m, g_y_display + S(LABEL_H + TOGGLE_H + 8), w, S(DISPLAY_HINT_H),
            L"Full screen fills the monitor without changing its resolution.", DT_LEFT | DT_SINGLELINE);
    if (g_lang_count > 1) {
        text_at(mem, g_f_label, C_DIM, m, g_y_lang, w, S(18), L"LANGUAGE", DT_LEFT | DT_SINGLELINE);
        text_at(mem, g_f_hint, C_DIM, m, g_y_lang + S(LABEL_H + TOGGLE_H + 8), w, S(LANG_HINT_H),
                L"The languages your copy of the game has.", DT_LEFT | DT_SINGLELINE);
    }

    BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(mb);
    DeleteDC(mem);
}

static void fill_round(HDC dc, const RECT* r, COLORREF fill, COLORREF line, int radius) {
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = CreatePen(PS_SOLID, 1, line);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, r->left, r->top, r->right, r->bottom, radius, radius);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(p);
}

static void draw_button(const DRAWITEMSTRUCT* d) {
    const int id = (int)d->CtlID;
    const int hot = d->hwndItem == g_hot, down = (d->itemState & ODS_SELECTED) != 0;
    const RECT full = d->rcItem;
    HDC mem = CreateCompatibleDC(d->hDC);
    HBITMAP mb = CreateCompatibleBitmap(d->hDC, full.right, full.bottom);
    HGDIOBJ old = SelectObject(mem, mb);
    RECT r = full;
    FillRect(mem, &r, g_bg);
    SetBkMode(mem, TRANSPARENT);
    const wchar_t* name = g_names[id - ID_RES_720];

    if (id == ID_SKIP || id == ID_FPS) {
        /* A check box: square, then the text. */
        const int box = S(18), by = (r.bottom - box) / 2;
        RECT b = { 0, by, box, by + box };
        if (is_on(id)) {
            fill_round(mem, &b, hot ? C_ACCENT_HOT : C_ACCENT, hot ? C_ACCENT_HOT : C_ACCENT, S(5));
            HPEN p = CreatePen(PS_SOLID, S(2), C_ON_ACCENT);
            HGDIOBJ op = SelectObject(mem, p);
            MoveToEx(mem, b.left + S(4), by + S(9), NULL);
            LineTo(mem, b.left + S(8), by + S(13));
            LineTo(mem, b.left + S(14), by + S(5));
            SelectObject(mem, op);
            DeleteObject(p);
        } else {
            fill_round(mem, &b, hot ? C_PANEL_HOT : C_PANEL, C_DIM, S(5));
        }
        RECT t = { box + S(10), 0, r.right, r.bottom };
        SelectObject(mem, g_f_hint);
        SetTextColor(mem, C_TEXT);
        DrawTextW(mem, name, -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    } else if (id == ID_LANG) {
        /* A selector: the language in the middle, arrows at the ends (each half steps). */
        const int i = lang_index();
        fill_round(mem, &r, hot || down ? C_PANEL_HOT : C_PANEL, hot || down ? C_PANEL_HOT : C_PANEL, S(10));
        SelectObject(mem, g_f_button);
        SetTextColor(mem, C_TEXT);
        DrawTextW(mem, i >= 0 ? g_langs[i]->name : L"", -1, &r,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        RECT a = r;
        a.left += S(16);
        a.right -= S(16);
        SetTextColor(mem, C_ACCENT);
        SelectObject(mem, g_f_arrow);
        DrawTextW(mem, L"\x2039", -1, &a, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextW(mem, L"\x203A", -1, &a, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
        const int accent = id == ID_PLAY || is_on(id);
        COLORREF fill = accent ? (hot || down ? C_ACCENT_HOT : C_ACCENT)
                               : (hot || down ? C_PANEL_HOT : C_PANEL);
        fill_round(mem, &r, fill, fill, S(10));
        SelectObject(mem, id == ID_PLAY ? g_f_play : g_f_button);
        SetTextColor(mem, accent ? C_ON_ACCENT : C_TEXT);
        DrawTextW(mem, name, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) {
        HPEN p = CreatePen(PS_SOLID, S(2), C_TEXT);
        HGDIOBJ ob = SelectObject(mem, GetStockObject(NULL_BRUSH)), op = SelectObject(mem, p);
        RoundRect(mem, full.left + 1, full.top + 1, full.right - 1, full.bottom - 1, S(10), S(10));
        SelectObject(mem, ob);
        SelectObject(mem, op);
        DeleteObject(p);
    }
    BitBlt(d->hDC, 0, 0, full.right, full.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(mb);
    DeleteDC(mem);
}

/* Hover highlight and the hand cursor on every button. */
static LRESULT CALLBACK button_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR sub, DWORD_PTR ref) {
    (void)sub; (void)ref;
    switch (msg) {
    case WM_MOUSEMOVE:
        if (g_hot != h) {
            HWND before = g_hot;
            g_hot = h;
            if (before) InvalidateRect(before, NULL, FALSE);
            InvalidateRect(h, NULL, FALSE);
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
        }
        break;
    case WM_MOUSELEAVE:
        if (g_hot == h) {
            g_hot = NULL;
            InvalidateRect(h, NULL, FALSE);
        }
        break;
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, IDC_HAND));
        return TRUE;
    case WM_GETDLGCODE:  /* the language selector takes Left/Right */
        if (GetDlgCtrlID(h) == ID_LANG)
            return DefSubclassProc(h, msg, wp, lp) | DLGC_WANTARROWS;
        break;
    case WM_KEYDOWN:
        if (GetDlgCtrlID(h) == ID_LANG && (wp == VK_LEFT || wp == VK_RIGHT)) {
            step_language(wp == VK_LEFT ? -1 : 1);
            refresh_choices(GetParent(h));
            return 0;
        }
        break;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

static void add(HWND parent, int id, int x, int y, int w, int h) {
    HWND c = CreateWindowExW(0, L"BUTTON", g_names[id - ID_RES_720],
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                             S(x), S(y), S(w), S(h), parent, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(NULL), NULL);
    SetWindowSubclass(c, button_proc, 0, 0);
}

/* Creates the buttons from the top down; returns the window's client height. */
static int layout(HWND hwnd) {
    const int half = (WIN_W - 2 * MARGIN - GAP) / 2;
    int y = BANNER_H + 22;
    g_y_res = S(y);
    y += LABEL_H;
    if (g_4k_ok) {
        const int third = (WIN_W - 2 * MARGIN - 2 * GAP) / 3;
        add(hwnd, ID_RES_720, MARGIN, y, third, TOGGLE_H);
        add(hwnd, ID_RES_2K, MARGIN + third + GAP, y, third, TOGGLE_H);
        add(hwnd, ID_RES_4K, MARGIN + 2 * (third + GAP), y, third, TOGGLE_H);
    } else {
        add(hwnd, ID_RES_720, MARGIN, y, half, TOGGLE_H);
        add(hwnd, ID_RES_2K, MARGIN + half + GAP, y, half, TOGGLE_H);
    }
    y += TOGGLE_H + 8 + RES_HINT_H + 14;
    g_y_display = S(y);
    y += LABEL_H;
    add(hwnd, ID_WINDOWED, MARGIN, y, half, TOGGLE_H);
    add(hwnd, ID_FULLSCREEN, MARGIN + half + GAP, y, half, TOGGLE_H);
    y += TOGGLE_H + 8 + DISPLAY_HINT_H + 14;
    if (g_lang_count > 1) {
        g_y_lang = S(y);
        y += LABEL_H;
        add(hwnd, ID_LANG, MARGIN, y, WIN_W - 2 * MARGIN, TOGGLE_H);
        y += TOGGLE_H + 8 + LANG_HINT_H + 14;
    }
    y += 2;
    add(hwnd, ID_FPS, MARGIN, y, WIN_W - 2 * MARGIN, SKIP_H);
    y += SKIP_H + 6;
    add(hwnd, ID_SKIP, MARGIN, y, WIN_W - 2 * MARGIN, SKIP_H);
    y += SKIP_H + 22;
    add(hwnd, ID_SAVES, MARGIN, y, 92, BUTTON_H);
    add(hwnd, ID_LOGS, MARGIN + 92 + GAP, y, 92, BUTTON_H);
    add(hwnd, ID_QUIT, WIN_W - MARGIN - 140 - GAP - 92, y, 92, BUTTON_H);
    add(hwnd, ID_PLAY, WIN_W - MARGIN - 140, y, 140, BUTTON_H);
    return y + BUTTON_H + MARGIN;
}

static LRESULT CALLBACK settings_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        /* Size the window to the layout, centred on the screen. */
        RECT r = { 0, 0, S(WIN_W), S(layout(hwnd)) };
        AdjustWindowRect(&r, (DWORD)GetWindowLongW(hwnd, GWL_STYLE), FALSE);
        const int w = r.right - r.left, h = r.bottom - r.top;
        SetWindowPos(hwnd, NULL, (GetSystemMetrics(SM_CXSCREEN) - w) / 2,
                     (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, SWP_NOZORDER);
        refresh_choices(hwnd);
        SetFocus(GetDlgItem(hwnd, ID_PLAY));
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        paint(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        draw_button((const DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_COMMAND: {
        const int id = LOWORD(wp);
        switch (id) {
        case ID_RES_720:    g_settings.scale = 1; break;
        case ID_RES_2K:     g_settings.scale = 2; break;
        case ID_RES_4K:     g_settings.scale = 3; g_settings.fullscreen = 1; break;
        case ID_WINDOWED:   /* 3840x2160 only plays full screen */
            g_settings.fullscreen = 0;
            if (g_settings.scale == 3) g_settings.scale = 2;
            break;
        case ID_FULLSCREEN: g_settings.fullscreen = 1; break;
        case ID_LANG: {
            /* A click on the left half steps back; Space and the right half step forward. */
            RECT r;
            POINT p;
            HWND b = (HWND)lp;
            GetClientRect(b, &r);
            GetCursorPos(&p);
            ScreenToClient(b, &p);
            step_language(PtInRect(&r, p) && p.x < r.right / 2 ? -1 : 1);
            break;
        }
        case ID_SKIP:       g_settings.skip = !g_settings.skip; break;
        case ID_FPS:        g_settings.show_fps = !g_settings.show_fps; break;
        case ID_SAVES:      open_folder(g_saves); break;
        case ID_LOGS:       open_folder(g_logs); break;
        case ID_PLAY:
        case IDOK:
            g_play = 1;
            DestroyWindow(hwnd);
            return 0;
        case ID_QUIT:
        case IDCANCEL:
            DestroyWindow(hwnd);
            return 0;
        }
        if (id >= ID_RES_720 && id <= ID_SKIP) refresh_choices(hwnd);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* Returns 1 to start the game, 0 if the player chose Quit. */
static int show_settings(HINSTANCE inst) {
    HDC screen = GetDC(NULL);
    g_dpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(NULL, screen);
    g_f_title = font(44, FW_BLACK, L"Segoe UI Black");
    g_f_sub = font(16, FW_NORMAL, L"Segoe UI");
    g_f_label = font(12, FW_SEMIBOLD, L"Segoe UI Semibold");
    g_f_button = font(15, FW_SEMIBOLD, L"Segoe UI Semibold");
    g_f_play = font(17, FW_BOLD, L"Segoe UI");
    g_f_hint = font(13, FW_NORMAL, L"Segoe UI");
    g_f_arrow = font(26, FW_BOLD, L"Segoe UI");
    g_bg = CreateSolidBrush(C_BG);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    g_banner = load_banner(g_art, S(WIN_W), S(BANNER_H));

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = settings_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g_bg;
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.lpszClassName = L"TokyoJungleLauncher";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(wc.lpszClassName, L"Tokyo Jungle",
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                              CW_USEDEFAULT, CW_USEDEFAULT, S(WIN_W), S(400), NULL, NULL, inst, NULL);
    /* Dark title bar (attribute 20 on Windows 10 20H1+ and 11, 19 before). */
    BOOL dark = TRUE;
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &dark, sizeof dark)))
        DwmSetWindowAttribute(hwnd, 19, &dark, sizeof dark);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {  /* Tab, Space, Enter = Play, Esc = Quit */
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    HFONT fonts[] = { g_f_title, g_f_sub, g_f_label, g_f_button, g_f_play, g_f_hint, g_f_arrow };
    for (size_t i = 0; i < sizeof fonts / sizeof fonts[0]; i++) DeleteObject(fonts[i]);
    if (g_banner) DeleteObject(g_banner);
    return g_play;
}

/* ---- RecompLauncher setup step (--prepare) --------------------------------- */

/* Runs BUILD.bat next to this launcher on the game folder, without a window.
 * Its output (with tj_build_all.ps1's "progress" lines) goes to our stdout,
 * which RecompLauncher reads. Returns BUILD.bat's exit code. */
static int prepare(const wchar_t* game) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    wchar_t bat[MAXP];
    join(bat, g_base, L"BUILD.bat");
    if (!exists(bat)) {
        static const char msg[] = "progress 0 BUILD.bat is missing next to TokyoJungle.exe\n";
        DWORD n;
        if (out && out != INVALID_HANDLE_VALUE) WriteFile(out, msg, sizeof msg - 1, &n, NULL);
        return 2;
    }

    wchar_t g[MAXP] = L"";
    if (game) {
        wcsncpy(g, game, MAXP - 1);
        g[MAXP - 1] = 0;
        strip_trailing_slashes(g);  /* "C:\x\" would end the quoted argument early */
    }
    wchar_t cmd[3 * MAXP];
    swprintf(cmd, 3 * MAXP, L"cmd.exe /d /s /c \"\"%ls\" -Progress%ls%ls%ls\"", bat,
             g[0] ? L" -Game \"" : L"", g, g[0] ? L"\"" : L"");

    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                            OPEN_EXISTING, 0, NULL);
    if (out && out != INVALID_HANDLE_VALUE) SetHandleInformation(out, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    if (err && err != INVALID_HANDLE_VALUE) SetHandleInformation(err, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    STARTUPINFOW si = { sizeof si };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in;
    si.hStdOutput = out;
    si.hStdError = (err && err != INVALID_HANDLE_VALUE) ? err : out;

    SetEnvironmentVariableW(L"TJ_NO_PAUSE", L"1");  /* BUILD.bat ends without "pause" */
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, g_base, &si, &pi))
        return 3;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
    return (int)code;
}

/* ---- game start ------------------------------------------------------------ */

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show) {
    (void)prev; (void)show; (void)cmdline;
    SetProcessDPIAware();  /* sharp text; the window scales itself by the DPI */

    wchar_t self[MAXP];
    GetModuleFileNameW(NULL, self, MAXP);
    wcscpy(g_base, self);
    wchar_t* slash = wcsrchr(g_base, L'\\');
    if (slash) *slash = 0;
    const wchar_t* selfname = slash ? slash + 1 : self;
    join(g_ini, g_base, L"launcher.ini");
    load_settings();
    g_4k_ok = monitor_fits_4k();
    if (g_settings.scale == 3 && !g_4k_ok) g_settings.scale = 2;  /* moved to a smaller monitor */

    /* Arguments one by one, so a --game path can't be read as an option. */
    int arg_play = 0, arg_2k = 0, arg_4k = 0, arg_full = 0, arg_prepare = 0;
    const wchar_t* arg_game = NULL;
    for (int i = 1; i < __argc; i++) {
        const wchar_t* a = __wargv[i];
        if (!_wcsicmp(a, L"--game") && i + 1 < __argc) arg_game = __wargv[++i];
        else if (!_wcsicmp(a, L"--prepare")) arg_prepare = 1;
        else if (wcsstr(a, L"-play")) arg_play = 1;
        else if (wcsstr(a, L"-2k") || wcsstr(a, L"-2K")) arg_2k = 1;
        else if (wcsstr(a, L"-4k") || wcsstr(a, L"-4K")) arg_4k = g_4k_ok;
        else if (wcsstr(a, L"-fullscreen")) arg_full = 1;
    }
    if (wcsstr(selfname, L"2K") || wcsstr(selfname, L"2k")) arg_2k = 1;
    if (arg_prepare) return prepare(arg_game);
    const int shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    /* Locate the engine folder and the recompiled executable. */
    wchar_t engine[MAXP], exe[MAXP], tmp[MAXP];
    const wchar_t* engine_dirs[] = { L"engine", L"build\\tokyojungle" };
    const wchar_t* exe_names[]   = { L"tokyojungle.exe", L"build-clang\\tokyojungle.exe" };
    int found = 0;
    for (int i = 0; i < 2 && !found; i++) {
        join(engine, g_base, engine_dirs[i]);
        for (int j = 0; j < 2 && !found; j++) {
            join(exe, engine, exe_names[j]);
            if (exists(exe)) found = 1;
        }
    }
    if (!found)
        return fail(L"The game (tokyojungle.exe) is not in engine\\ or build\\tokyojungle\\ next to this launcher.", g_base);

    join(tmp, engine, L"input\\EBOOT.ELF");
    if (!exists(tmp)) return fail(L"The decrypted EBOOT.ELF is missing:", tmp);
    join(tmp, engine, L"input\\PARAM.SFO");
    if (!exists(tmp)) return fail(L"PARAM.SFO is missing:", tmp);

    /* Game folder: --game, else [paths] game= in launcher.ini (written by
     * BUILD.bat; a name next to this launcher or a full path), NPUA80523 by default. */
    wchar_t game_dir[MAXP], game[MAXP];
    if (arg_game) {
        wcsncpy(game_dir, arg_game, MAXP - 1);
        game_dir[MAXP - 1] = 0;
    } else {
        GetPrivateProfileStringW(L"paths", L"game", L"NPUA80523", game_dir, MAXP, g_ini);
    }
    strip_trailing_slashes(game_dir);
    if (is_absolute(game_dir)) wcscpy(game, game_dir);
    else join(game, g_base, game_dir);
    join(tmp, game, L"USRDIR");
    if (!exists(tmp)) return fail(L"The extracted game folder (with USRDIR inside) is missing:", game);

    wchar_t cache[MAXP], controls[MAXP], out_log[MAXP], err_log[MAXP];
    join(g_saves, engine, L"savedata");
    join(cache, engine, L"shader-cache");
    join(controls, engine, L"controls.ini");
    join(g_logs, g_base, L"logs");
    join(g_art, game, L"PIC1.PNG");
    find_languages(game);

    if (!arg_play && !arg_2k && !arg_4k && !arg_full && (!g_settings.skip || shift)) {
        if (!show_settings(inst)) return 0;
        save_settings();
    }
    if (arg_2k) g_settings.scale = 2;
    if (arg_4k) g_settings.scale = 3;
    if (arg_full || g_settings.scale == 3) g_settings.fullscreen = 1;

    CreateDirectoryW(g_saves, NULL);
    CreateDirectoryW(cache, NULL);
    CreateDirectoryW(g_logs, NULL);
    join(out_log, g_logs, L"stdout.log");
    join(err_log, g_logs, L"stderr.log");

    /* Same environment as launch_tokyojungle.ps1 -Run -Recommended. */
    SetEnvironmentVariableW(L"PS3_VFS_ROOT", game);
    SetEnvironmentVariableW(L"PS3_HDD_GAME_ROOT", game);
    SetEnvironmentVariableW(L"PS3_VFS_READONLY", L"1");
    SetEnvironmentVariableW(L"PS3_TITLE", L"Tokyo Jungle");
    SetEnvironmentVariableW(L"PS3_SAVEDATA_ROOT", g_saves);
    SetEnvironmentVariableW(L"TJ_SHADER_CACHE_DIR", cache);
    SetEnvironmentVariableW(L"TJ_CONTROLS_FILE", controls);
    SetEnvironmentVariableW(L"TJ_STDOUT_FILE", out_log);
    SetEnvironmentVariableW(L"TJ_STDERR_FILE", err_log);

    static const wchar_t* recommended[][2] = {
        { L"TJ_AUDIO_BUFFER_MS", L"60" },       { L"TJ_AUDIO_MMCSS", L"1" },
        { L"TJ_BLIT_CLIP_ABSOLUTE", L"1" },     { L"TJ_BLIT_SNAPSHOT_POOL", L"1" },
        { L"TJ_DISABLE_MLAA", L"1" },           { L"TJ_EDGE_NOWAIT", L"1" },
        { L"TJ_FIFO_KICK_WAIT", L"1" },         { L"TJ_FLIP30_LIMIT", L"9" },
        { L"TJ_FLIP_PROMOTE", L"1" },           { L"TJ_FPS_TRACE", L"1" },
        { L"TJ_GCM_INTERRUPT_WORKER", L"1" },   { L"TJ_GPU_COMPLETION_REUSE", L"1" },
        { L"TJ_HIGH_QOS", L"1" },               { L"TJ_LABEL_EARLY_MEMO", L"1" },
        { L"TJ_LOOKUP_FASTPATH", L"1" },        { L"TJ_PREFIX_OVERLAP", L"1" },
        { L"TJ_PREFIX_OWNERSHIP", L"1" },       { L"TJ_PREFIX_QUEUED_PAIR", L"1" },
        { L"TJ_PREFIX_QUEUE_AHEAD", L"1" },     { L"TJ_PREFIX_REPLAY_PREPARE", L"1" },
        { L"TJ_SHADER_PREFETCH", L"1" },        { L"TJ_SNAPSHOT_LATE_PROOF", L"1" },
        { L"TJ_SPU_CTX_REUSE", L"1" },          { L"TJ_TEXTURE_LABEL_BATCH", L"1" },
        { L"TJ_TEXTURE_LABEL_CAP", L"32" },     { L"TJ_TEXTURE_LABEL_EARLY", L"3" },
        { L"TJ_TEXTURE_SNAPSHOT_HINT_RETARGET", L"1" },
        { L"TJ_TEXTURE_SNAPSHOT_RETAIN", L"1" },{ L"TJ_TEXTURE_WRITE_WATCH", L"1" },
        { L"TJ_VERTEX_PARALLEL", L"8" },        { L"TJ_VERTEX_PLAN", L"1" },
        { L"TJ_VP_UCODE_HASH_REUSE", L"1" },
    };
    for (size_t i = 0; i < sizeof recommended / sizeof recommended[0]; i++)
        SetEnvironmentVariableW(recommended[i][0], recommended[i][1]);

    if (g_settings.scale > 1) {
        SetEnvironmentVariableW(L"TJ_RENDER_SCALE", g_settings.scale == 3 ? L"3" : L"2");
        SetEnvironmentVariableW(L"TJ_VBLANK_SOURCE", L"display");
        SetEnvironmentVariableW(L"TJ_PRESENT_PHASE", L"1");
    }
    if (g_settings.fullscreen)
        SetEnvironmentVariableW(L"TJ_WINDOW_MODE", L"borderless");
    /* The FPS counter's start value; the game's Options page (F2) saves changes to this file. */
    SetEnvironmentVariableW(L"TJ_SHOW_FPS", g_settings.show_fps ? L"1" : L"0");
    SetEnvironmentVariableW(L"TJ_OPTIONS_FILE", g_ini);
    if (g_settings.language >= 0) {  /* read by the game's cellSysutilGetSystemParamInt */
        wchar_t v[8];
        swprintf(v, 8, L"%d", g_settings.language);
        SetEnvironmentVariableW(L"TJ_SYSTEM_LANGUAGE", v);
    }

    /* Start the game with the engine folder as working directory and wait. */
    wchar_t cmd[MAXP + 4];
    swprintf(cmd, MAXP + 4, L"\"%ls\"", exe);
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, engine, &si, &pi))
        return fail(L"Could not start the game:", exe);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    /* A crash ends the game with an NTSTATUS error code (0xC0000005 access
     * violation, 0xC0000409 fail-fast, 0xC00000FD stack overflow...). Say so
     * and point at the files a bug report needs. */
    if (code >= 0xC0000000u || code == 0x80000003u) {
        wchar_t text[MAXP + 768];
        swprintf(text, MAXP + 768,
                 L"Tokyo Jungle closed unexpectedly (error 0x%08lX).\n\n"
                 L"To report it, attach stderr.log, stdout.log and any crash-*.dmp from:\n%ls\n\n"
                 L"Open the logs folder?",
                 (unsigned long)code, g_logs);
        if (MessageBoxW(NULL, text, L"Tokyo Jungle", MB_YESNO | MB_ICONERROR) == IDYES)
            open_folder(g_logs);
    }
    return (int)code;
}
