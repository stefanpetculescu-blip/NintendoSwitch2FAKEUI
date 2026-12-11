#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <fstream>
#include <ctime>
#include <cwchar>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

namespace {

    enum class Screen {
        InitialSetup,
        HomeMenu,
        EShop,
        Settings,
        GameChatModal,
        ErrorModal
    };

    struct Game {
        std::wstring title;
        std::wstring subtitle;
        std::wstring platform; // L"SWITCH 2" or L"SWITCH"
        int price;
        bool installed;
        Color c1;
        Color c2;
    };

    struct ClickZone {
        RectF rect;
        int actionId;
    };

    // Action IDs
    constexpr int ACT_NONE = 0;
    constexpr int ACT_SETUP_LANG_RO = 10;
    constexpr int ACT_SETUP_LANG_EN = 11;
    constexpr int ACT_SETUP_NEXT = 12;
    constexpr int ACT_SETUP_AVATAR_0 = 20;
    constexpr int ACT_SETUP_AVATAR_1 = 21;
    constexpr int ACT_SETUP_AVATAR_2 = 22;
    constexpr int ACT_SETUP_AVATAR_3 = 23;

    constexpr int ACT_TILE_BASE = 100;
    constexpr int ACT_DOCK_CHAT = 200;
    constexpr int ACT_DOCK_NEWS = 201;
    constexpr int ACT_DOCK_ESHOP = 202;
    constexpr int ACT_DOCK_ALBUM = 203;
    constexpr int ACT_DOCK_CTRL = 204;
    constexpr int ACT_DOCK_SETTINGS = 205;
    constexpr int ACT_DOCK_SLEEP = 206;

    constexpr int ACT_BACK_HOME = 300;
    constexpr int ACT_ESHOP_BUY_BASE = 400;

    constexpr int ACT_SET_TAB_SYS = 500;
    constexpr int ACT_SET_TAB_THEME = 501;
    constexpr int ACT_SET_TAB_NET = 502;
    constexpr int ACT_SET_THEME_BLACK = 510;
    constexpr int ACT_SET_THEME_WHITE = 511;
    constexpr int ACT_SET_RESET = 520;
    constexpr int ACT_MODAL_CLOSE = 600;

    HWND g_hwnd = nullptr;
    ULONG_PTR g_gdiplusToken = 0;

    Screen g_screen = Screen::InitialSetup;
    Screen g_prevScreen = Screen::HomeMenu;
    int g_setupStep = 0; // 0=Lang, 1=WiFi, 2=Profile, 3=Done
    bool g_darkTheme = true;
    std::wstring g_lang = L"Romana";
    std::wstring g_nickname = L"Player1";
    int g_avatarIdx = 0;
    int g_balance = 320;
    int g_selectedTile = 0;
    int g_settingsTab = 0; // 0=System, 1=Themes, 2=Internet
    std::wstring g_modalTitle;
    std::wstring g_modalBody;
    std::wstring g_modalCode;

    std::vector<Game> g_games;
    std::vector<ClickZone> g_zones;

    const Color AVATAR_COLORS[4] = {
        Color(255, 230, 0, 18),    // Nintendo Red
        Color(255, 0, 174, 239),   // Switch 2 Cyan
        Color(255, 46, 204, 113),  // Yoshi Green
        Color(255, 243, 156, 18)   // Gold Star
    };

    void InitGames() {
        g_games = {
            {L"Mario Kart World", L"Nintendo", L"SWITCH 2", 70, true, Color(255, 220, 38, 38), Color(255, 245, 158, 11)},
            {L"Donkey Kong Bananza", L"Nintendo", L"SWITCH 2", 70, true, Color(255, 180, 83, 9), Color(255, 234, 179, 8)},
            {L"Metroid Prime 4: Beyond", L"Nintendo", L"SWITCH 2", 70, true, Color(255, 30, 58, 138), Color(255, 6, 182, 212)},
            {L"Zelda: Tears of the Kingdom", L"Switch 2 Edition", L"SWITCH 2", 70, true, Color(255, 6, 95, 70), Color(255, 52, 211, 153)},
            {L"Super Mario Bros. Wonder", L"Nintendo", L"SWITCH", 60, true, Color(255, 190, 24, 93), Color(255, 251, 113, 133)},
            {L"Animal Crossing: New Horizons", L"Switch 2 Edition", L"SWITCH 2", 65, false, Color(255, 13, 148, 136), Color(255, 110, 231, 183)},
            {L"Super Smash Bros. Ultimate", L"Nintendo", L"SWITCH", 60, false, Color(255, 30, 41, 59), Color(255, 239, 68, 68)},
            {L"Hollow Knight: Silksong", L"Team Cherry", L"SWITCH 2", 30, false, Color(255, 88, 28, 135), Color(255, 232, 121, 249)}
        };
    }

    std::wstring GetSavePath() {
        wchar_t buf[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        std::wstring s(buf);
        size_t p = s.find_last_of(L"\\/");
        if (p != std::wstring::npos) s = s.substr(0, p + 1);
        return s + L"ns2_qlaunch_save.dat";
    }

    void SaveState() {
        std::wofstream f(GetSavePath());
        if (!f.is_open()) return;
        f << (g_screen == Screen::InitialSetup ? 0 : 1) << L"\n";
        f << (g_darkTheme ? 1 : 0) << L"\n";
        f << g_avatarIdx << L"\n";
        f << g_balance << L"\n";
        f << g_lang << L"\n";
        f << g_nickname << L"\n";
        for (const auto& g : g_games) {
            f << (g.installed ? 1 : 0) << L"\n";
        }
    }

    void LoadState() {
        InitGames();
        std::wifstream f(GetSavePath());
        if (!f.is_open()) {
            g_screen = Screen::InitialSetup;
            g_setupStep = 0;
            return;
        }
        int done = 0, dark = 1;
        if (!(f >> done >> dark >> g_avatarIdx >> g_balance)) {
            g_screen = Screen::InitialSetup;
            return;
        }
        f.ignore();
        std::getline(f, g_lang);
        std::getline(f, g_nickname);
        for (auto& g : g_games) {
            int inst = 0;
            if (f >> inst) g.installed = (inst == 1);
        }
        g_darkTheme = (dark == 1);
        g_screen = (done == 1) ? Screen::HomeMenu : Screen::InitialSetup;
    }

    void DoFactoryReset() {
        DeleteFileW(GetSavePath().c_str());
        g_darkTheme = true;
        g_lang = L"Romana";
        g_nickname = L"Player1";
        g_avatarIdx = 0;
        g_balance = 320;
        g_selectedTile = 0;
        g_setupStep = 0;
        InitGames();
        g_screen = Screen::InitialSetup;
    }

    void AddRoundRectPath(GraphicsPath& path, RectF r, REAL radius) {
        REAL d = radius * 2.0f;
        path.AddArc(r.X, r.Y, d, d, 180, 90);
        path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
        path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
        path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
        path.CloseFigure();
    }

    void FillRoundRect(Graphics& g, Brush* brush, RectF r, REAL radius) {
        GraphicsPath path;
        AddRoundRectPath(path, r, radius);
        g.FillPath(brush, &path);
    }

    void DrawRoundRect(Graphics& g, Pen* pen, RectF r, REAL radius) {
        GraphicsPath path;
        AddRoundRectPath(path, r, radius);
        g.DrawPath(pen, &path);
    }

    void DrawTextBox(Graphics& g, const std::wstring& text, const Font& font, Brush* brush, RectF r, StringAlignment align = StringAlignmentNear, StringAlignment lineAlign = StringAlignmentCenter) {
        StringFormat fmt;
        fmt.SetAlignment(align);
        fmt.SetLineAlignment(lineAlign);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        g.DrawString(text.c_str(), -1, &font, r, &fmt, brush);
    }

    std::wstring GetCurrentTimeStr() {
        std::time_t now = std::time(nullptr);
        std::tm localTm = {};
        localtime_s(&localTm, &now);
        wchar_t buf[16] = {};
        swprintf_s(buf, L"%02d:%02d", localTm.tm_hour, localTm.tm_min);
        return buf;
    }

    void OpenErrorModal(const std::wstring& code, const std::wstring& title, const std::wstring& body) {
        g_prevScreen = g_screen;
        g_modalCode = code;
        g_modalTitle = title;
        g_modalBody = body;
        g_screen = Screen::ErrorModal;
    }

    void DrawTopStatusBar(Graphics& g, const Font& fRegular, const Font& fBold, Color textMain, Color textDim) {
        SolidBrush brMain(textMain);
        SolidBrush brDim(textDim);

        // Avatar circular stanga sus
        RectF avRect(42, 24, 46, 46);
        SolidBrush brAv(AVATAR_COLORS[g_avatarIdx % 4]);
        g.FillEllipse(&brAv, avRect);
        Pen penAv(g_darkTheme ? Color(255, 255, 255, 255) : Color(255, 40, 40, 45), 2.0f);
        g.DrawEllipse(&penAv, avRect);

        std::wstring initial = g_nickname.empty() ? L"P" : g_nickname.substr(0, 1);
        SolidBrush brWhite(Color(255, 255, 255, 255));
        DrawTextBox(g, initial, fBold, &brWhite, avRect, StringAlignmentCenter, StringAlignmentCenter);
        DrawTextBox(g, g_nickname + L"'s Page", fRegular, &brDim, RectF(98, 24, 240, 46));

        // Dreapta sus: Ceas, Wi-Fi, Baterie 100%
        std::wstring timeStr = GetCurrentTimeStr();
        DrawTextBox(g, timeStr, fBold, &brMain, RectF(835, 24, 75, 46), StringAlignmentFar);

        // Icon Wi-Fi stilizat
        Pen penWifi(textMain, 2.2f);
        g.DrawArc(&penWifi, 922.0f, 38.0f, 22.0f, 22.0f, 225, 90);
        g.DrawArc(&penWifi, 926.0f, 43.0f, 14.0f, 14.0f, 225, 90);
        g.FillEllipse(&brMain, 931.5f, 50.0f, 3.5f, 3.5f);

        // Baterie 100%
        DrawTextBox(g, L"100%", fRegular, &brMain, RectF(952, 24, 58, 46), StringAlignmentFar);
        Pen penBat(textMain, 1.8f);
        g.DrawRectangle(&penBat, 1016.0f, 39.0f, 32.0f, 16.0f);
        g.FillRectangle(&brMain, 1048.0f, 43.0f, 3.0f, 8.0f);
        SolidBrush brGreen(Color(255, 46, 204, 113));
        g.FillRectangle(&brGreen, 1019.0f, 42.0f, 26.0f, 10.0f);
    }

    void DrawBottomBar(Graphics& g, const Font& fRegular, const Font& fBold, Color textMain, Color lineCol, const std::wstring& rightHints) {
        Pen penLine(lineCol, 1.5f);
        g.DrawLine(&penLine, 36.0f, 588.0f, 1068.0f, 588.0f);

        SolidBrush brMain(textMain);
        DrawTextBox(g, L"Nintendo Switch 2  •  qlaunch 20.1.0", fRegular, &brMain, RectF(44, 596, 400, 32));
        DrawTextBox(g, rightHints, fBold, &brMain, RectF(500, 596, 560, 32), StringAlignmentFar);
    }

    void DrawInitialSetup(Graphics& g, const Font& fTitle, const Font& fSub, const Font& fReg, const Font& fBold) {
        SolidBrush brWhite(Color(255, 245, 247, 250));
        SolidBrush brSub(Color(255, 175, 185, 200));
        SolidBrush brCard(Color(255, 36, 40, 48));
        SolidBrush brCyan(Color(255, 0, 184, 230));
        SolidBrush brDarkText(Color(255, 15, 20, 28));

        // Header Switch 2 First-Time Setup
        FillRoundRect(g, &brCyan, RectF(50, 36, 130, 30), 8.0f);
        DrawTextBox(g, L"SWITCH 2 OS", fBold, &brDarkText, RectF(50, 36, 130, 30), StringAlignmentCenter);
        DrawTextBox(g, L"Initial Console Setup  (" + std::to_wstring(g_setupStep + 1) + L" / 4)", fSub, &brSub, RectF(195, 36, 500, 30));

        FillRoundRect(g, &brCard, RectF(50, 86, 1004, 475), 18.0f);

        if (g_setupStep == 0) {
            DrawTextBox(g, L"Select System Language", fTitle, &brWhite, RectF(90, 115, 800, 44));
            DrawTextBox(g, L"Choose the language displayed on the HOME Menu and system screens.", fReg, &brSub, RectF(90, 165, 800, 30));

            RectF rRo(90, 230, 380, 68);
            RectF rEn(90, 315, 380, 68);
            SolidBrush brBtn(Color(255, 50, 56, 66));
            FillRoundRect(g, &brBtn, rRo, 12.0f);
            FillRoundRect(g, &brBtn, rEn, 12.0f);

            Pen penSel(Color(255, 0, 210, 255), 3.5f);
            if (g_lang == L"Romana") DrawRoundRect(g, &penSel, rRo, 12.0f);
            else DrawRoundRect(g, &penSel, rEn, 12.0f);

            DrawTextBox(g, L"Romana (Romania)", fSub, &brWhite, RectF(115, 230, 330, 68));
            DrawTextBox(g, L"English (Europe)", fSub, &brWhite, RectF(115, 315, 330, 68));

            g_zones.push_back({ rRo, ACT_SETUP_LANG_RO });
            g_zones.push_back({ rEn, ACT_SETUP_LANG_EN });
        }
        else if (g_setupStep == 1) {
            DrawTextBox(g, L"Internet Connection", fTitle, &brWhite, RectF(90, 115, 800, 44));
            DrawTextBox(g, L"Searching for nearby Wi-Fi 6 / 5GHz networks...", fReg, &brSub, RectF(90, 165, 800, 30));

            RectF rNet(90, 230, 880, 74);
            SolidBrush brBtn(Color(255, 50, 56, 66));
            FillRoundRect(g, &brBtn, rNet, 12.0f);
            Pen penSel(Color(255, 46, 204, 113), 3.0f);
            DrawRoundRect(g, &penSel, rNet, 12.0f);

            DrawTextBox(g, L"Home_WiFi_5G  (WPA3-Personal)", fSub, &brWhite, RectF(115, 230, 500, 74));
            SolidBrush brOk(Color(255, 46, 204, 113));
            DrawTextBox(g, L"Connected  •  NAT Type A", fBold, &brOk, RectF(640, 230, 300, 74), StringAlignmentFar);
        }
        else if (g_setupStep == 2) {
            DrawTextBox(g, L"Create User Profile", fTitle, &brWhite, RectF(90, 115, 800, 44));
            DrawTextBox(g, L"Select an icon color for your Nintendo Switch 2 profile (User: " + g_nickname + L"):", fReg, &brSub, RectF(90, 165, 850, 30));

            for (int i = 0; i < 4; ++i) {
                RectF rAv(90.0f + i * 125.0f, 235.0f, 96.0f, 96.0f);
                SolidBrush brA(AVATAR_COLORS[i]);
                g.FillEllipse(&brA, rAv);
                if (g_avatarIdx == i) {
                    Pen penSel(Color(255, 0, 210, 255), 4.5f);
                    g.DrawEllipse(&penSel, rAv.X - 5, rAv.Y - 5, rAv.Width + 10, rAv.Height + 10);
                }
                DrawTextBox(g, g_nickname.substr(0, 1), fTitle, &brWhite, rAv, StringAlignmentCenter);
                g_zones.push_back({ rAv, ACT_SETUP_AVATAR_0 + i });
            }
            DrawTextBox(g, L"Tip: Poti apasa tastele 1-4 sau click pe culoarea dorita.", fReg, &brSub, RectF(90, 365, 700, 30));
        }
        else {
            DrawTextBox(g, L"Console Setup Complete!", fTitle, &brWhite, RectF(90, 125, 800, 44));
            DrawTextBox(g, L"Nintendo Switch 2 system software (qlaunch) is ready to launch.", fSub, &brSub, RectF(90, 185, 850, 36));
            DrawTextBox(g, L"• User Profile: " + g_nickname + L"\n• System Language: " + g_lang + L"\n• Network: Home_WiFi_5G (Connected)",
                fReg, &brWhite, RectF(90, 245, 700, 120), StringAlignmentNear, StringAlignmentNear);
        }

        // Buton Next / Finish dreapta jos in card
        RectF rNext(760, 475, 250, 56);
        FillRoundRect(g, &brCyan, rNext, 14.0f);
        DrawTextBox(g, (g_setupStep < 3) ? L"Next  [A]" : L"Start HOME Menu  [A]", fBold, &brDarkText, rNext, StringAlignmentCenter);
        g_zones.push_back({ rNext, ACT_SETUP_NEXT });
    }

    void DrawHomeMenu(Graphics& g, const Font& fTitle, const Font& fSub, const Font& fReg, const Font& fBold) {
        Color textMain = g_darkTheme ? Color(255, 245, 247, 250) : Color(255, 28, 30, 36);
        Color textDim = g_darkTheme ? Color(255, 165, 175, 190) : Color(255, 100, 108, 120);
        Color lineCol = g_darkTheme ? Color(255, 55, 60, 70) : Color(255, 205, 210, 220);

        DrawTopStatusBar(g, fReg, fBold, textMain, textDim);

        // Colectam jocurile instalate
        std::vector<int> installedIndices;
        for (size_t i = 0; i < g_games.size(); ++i) {
            if (g_games[i].installed) installedIndices.push_back(static_cast<int>(i));
        }
        if (g_selectedTile >= static_cast<int>(installedIndices.size())) {
            g_selectedTile = installedIndices.empty() ? 0 : static_cast<int>(installedIndices.size()) - 1;
        }

        // Titlul jocului selectat deasupra randului de tile-uri (exact ca pe Switch!)
        if (!installedIndices.empty()) {
            const Game& sel = g_games[installedIndices[g_selectedTile]];
            SolidBrush brCyanText(g_darkTheme ? Color(255, 0, 210, 255) : Color(255, 0, 130, 195));
            DrawTextBox(g, sel.title, fSub, &brCyanText, RectF(46, 118, 980, 34));
        }

        // Randul orizontal de tile-uri patrate (max 5 vizibile odata, cu scroll)
        int startIdx = 0;
        if (g_selectedTile >= 4) startIdx = g_selectedTile - 3;

        const float tileSize = 196.0f;
        const float gap = 22.0f;
        const float startX = 46.0f;
        const float startY = 162.0f;

        for (int slot = 0; slot < 5; ++slot) {
            int listPos = startIdx + slot;
            float x = startX + slot * (tileSize + gap);
            RectF rTile(x, startY, tileSize, tileSize);

            if (listPos < static_cast<int>(installedIndices.size())) {
                int gameIdx = installedIndices[listPos];
                const Game& gm = g_games[gameIdx];

                LinearGradientBrush grad(rTile, gm.c1, gm.c2, LinearGradientModeForwardDiagonal);
                FillRoundRect(g, &grad, rTile, 16.0f);

                // Banda Platforma (SWITCH 2 / SWITCH) sus pe coperta
                SolidBrush brBadge(gm.platform == L"SWITCH 2" ? Color(230, 220, 0, 18) : Color(210, 20, 20, 25));
                FillRoundRect(g, &brBadge, RectF(x + 12, startY + 12, 92, 24), 6.0f);
                SolidBrush brWhite(Color(255, 255, 255, 255));
                FontFamily ff(L"Segoe UI");
                Font fTiny(&ff, 11, FontStyleBold, UnitPixel);
                DrawTextBox(g, gm.platform, fTiny, &brWhite, RectF(x + 12, startY + 12, 92, 24), StringAlignmentCenter);

                // Titlu pe coperta
                DrawTextBox(g, gm.title, fBold, &brWhite, RectF(x + 14, startY + 52, tileSize - 28, 95), StringAlignmentNear, StringAlignmentNear);
                SolidBrush brSubCov(Color(235, 240, 245, 255));
                DrawTextBox(g, gm.subtitle, fTiny, &brSubCov, RectF(x + 14, startY + 156, tileSize - 28, 24));

                // Chenar luminos cyan pe tile-ul selectat
                if (listPos == g_selectedTile) {
                    Pen penGlow(Color(255, 0, 220, 255), 5.0f);
                    DrawRoundRect(g, &penGlow, RectF(x - 5, startY - 5, tileSize + 10, tileSize + 10), 20.0f);
                }

                g_zones.push_back({ rTile, ACT_TILE_BASE + listPos });
            }
            else {
                // Slot gol (exact ca pe Switch cand ai mai putine jocuri)
                SolidBrush brEmpty(g_darkTheme ? Color(255, 38, 42, 50) : Color(255, 218, 222, 230));
                FillRoundRect(g, &brEmpty, rTile, 16.0f);
            }
        }

        // Dock-ul circular de jos (7 butoane: GameChat, News, eShop, Album, Controllers, Settings, Sleep)
        struct DockItem {
            std::wstring label;
            std::wstring glyph;
            Color iconColor;
            int action;
        };

        std::vector<DockItem> dock = {
            {L"GameChat", L"C", Color(255, 0, 184, 230), ACT_DOCK_CHAT},
            {L"News", L"N", Color(255, 230, 0, 18), ACT_DOCK_NEWS},
            {L"Nintendo eShop", L"Shop", Color(255, 245, 130, 32), ACT_DOCK_ESHOP},
            {L"Album", L"Pic", Color(255, 52, 152, 219), ACT_DOCK_ALBUM},
            {L"Controllers", L"Joy", Color(255, 155, 165, 180), ACT_DOCK_CTRL},
            {L"System Settings", L"Set", Color(255, 130, 140, 155), ACT_DOCK_SETTINGS},
            {L"Sleep Mode", L"Zzz", Color(255, 110, 120, 135), ACT_DOCK_SLEEP}
        };

        const float circleSize = 68.0f;
        const float dockGap = 24.0f;
        const float totalDockW = dock.size() * circleSize + (dock.size() - 1) * dockGap;
        const float dockStartX = (1104.0f - totalDockW) / 2.0f;
        const float dockY = 438.0f;

        SolidBrush brCircleBg(g_darkTheme ? Color(255, 45, 50, 60) : Color(255, 255, 255, 255));
        SolidBrush brDim(textDim);

        for (size_t i = 0; i < dock.size(); ++i) {
            float cx = dockStartX + i * (circleSize + dockGap);
            RectF rCirc(cx, dockY, circleSize, circleSize);
            g.FillEllipse(&brCircleBg, rCirc);

            SolidBrush brGlyph(dock[i].iconColor);
            DrawTextBox(g, dock[i].glyph, fBold, &brGlyph, rCirc, StringAlignmentCenter);
            DrawTextBox(g, dock[i].label, fReg, &brDim, RectF(cx - 18, dockY + 74, circleSize + 36, 24), StringAlignmentCenter);

            g_zones.push_back({ rCirc, dock[i].action });
        }

        DrawBottomBar(g, fReg, fBold, textMain, lineCol, L"[Arrows] Select   |   [B] Back   |   [A / Click] Start");
    }

    void DrawEShop(Graphics& g, const Font& fTitle, const Font& fSub, const Font& fReg, const Font& fBold) {
        // eShop pe Switch are fundal portocaliu-cald / alb curat
        SolidBrush brHeader(Color(255, 245, 124, 0));
        g.FillRectangle(&brHeader, 0.0f, 0.0f, 1104.0f, 76.0f);

        SolidBrush brWhite(Color(255, 255, 255, 255));
        DrawTextBox(g, L"Nintendo eShop  (Switch 2 & Switch)", fTitle, &brWhite, RectF(40, 16, 560, 44));
        DrawTextBox(g, L"Funds: " + std::to_wstring(g_balance) + L" EUR", fSub, &brWhite, RectF(780, 16, 280, 44), StringAlignmentFar);

        Color textMain = g_darkTheme ? Color(255, 245, 247, 250) : Color(255, 28, 30, 36);
        Color textDim = g_darkTheme ? Color(255, 165, 175, 190) : Color(255, 100, 108, 120);
        Color lineCol = g_darkTheme ? Color(255, 55, 60, 70) : Color(255, 205, 210, 220);

        SolidBrush brRowBg(g_darkTheme ? Color(255, 38, 42, 50) : Color(255, 255, 255, 255));
        SolidBrush brMain(textMain);
        SolidBrush brDim(textDim);

        for (size_t i = 0; i < g_games.size(); ++i) {
            float y = 94.0f + i * 60.0f;
            RectF rRow(40, y, 1024, 52);
            FillRoundRect(g, &brRowBg, rRow, 10.0f);

            // Patrat mic de coperta
            LinearGradientBrush grad(RectF(48, y + 6, 40, 40), g_games[i].c1, g_games[i].c2, LinearGradientModeForwardDiagonal);
            FillRoundRect(g, &grad, RectF(48, y + 6, 40, 40), 6.0f);

            DrawTextBox(g, g_games[i].title, fBold, &brMain, RectF(102, y + 4, 460, 26));
            DrawTextBox(g, g_games[i].platform + L"  •  " + g_games[i].subtitle, fReg, &brDim, RectF(102, y + 27, 460, 22));

            RectF rBuy(830, y + 8, 220, 36);
            if (g_games[i].installed) {
                SolidBrush brDone(Color(255, 90, 98, 110));
                FillRoundRect(g, &brDone, rBuy, 8.0f);
                DrawTextBox(g, L"Purchased", fBold, &brWhite, rBuy, StringAlignmentCenter);
            }
            else {
                SolidBrush brOrange(Color(255, 245, 124, 0));
                FillRoundRect(g, &brOrange, rBuy, 8.0f);
                DrawTextBox(g, L"Buy  " + std::to_wstring(g_games[i].price) + L" EUR", fBold, &brWhite, rBuy, StringAlignmentCenter);
            }
            g_zones.push_back({ rBuy, ACT_ESHOP_BUY_BASE + static_cast<int>(i) });
        }

        RectF rBack(40, 594, 180, 34);
        g_zones.push_back({ rBack, ACT_BACK_HOME });
        DrawBottomBar(g, fReg, fBold, textMain, lineCol, L"[B / Esc] Return to HOME Menu");
    }

    void DrawSettings(Graphics& g, const Font& fTitle, const Font& fSub, const Font& fReg, const Font& fBold) {
        Color textMain = g_darkTheme ? Color(255, 245, 247, 250) : Color(255, 28, 30, 36);
        Color textDim = g_darkTheme ? Color(255, 165, 175, 190) : Color(255, 100, 108, 120);
        Color lineCol = g_darkTheme ? Color(255, 55, 60, 70) : Color(255, 205, 210, 220);

        SolidBrush brMain(textMain);
        SolidBrush brDim(textDim);

        DrawTextBox(g, L"System Settings", fTitle, &brMain, RectF(44, 24, 500, 44));
        Pen penTop(lineCol, 1.5f);
        g.DrawLine(&penTop, 36.0f, 76.0f, 1068.0f, 76.0f);

        // Sidebar stanga (exact ca pe Switch)
        const wchar_t* tabs[3] = { L"System & Reset", L"Themes", L"Internet" };
        for (int i = 0; i < 3; ++i) {
            RectF rTab(44, 100.0f + i * 58.0f, 270, 48);
            if (g_settingsTab == i) {
                SolidBrush brSel(g_darkTheme ? Color(255, 45, 52, 64) : Color(255, 225, 232, 240));
                FillRoundRect(g, &brSel, rTab, 8.0f);
                SolidBrush brCyanBar(Color(255, 0, 200, 245));
                g.FillRectangle(&brCyanBar, 44.0f, 108.0f + i * 58.0f, 5.0f, 32.0f);
            }
            DrawTextBox(g, tabs[i], fSub, &brMain, RectF(64, 100.0f + i * 58.0f, 240, 48));
            g_zones.push_back({ rTab, ACT_SET_TAB_SYS + i });
        }

        g.DrawLine(&penTop, 336.0f, 92.0f, 336.0f, 570.0f);

        // Panou dreapta
        if (g_settingsTab == 0) {
            DrawTextBox(g, L"System Update & Console Information", fSub, &brMain, RectF(368, 100, 680, 34));
            DrawTextBox(g, L"Current Version: 20.1.0-NS2 (qlaunch Horizon Shell)\n"
                L"Active User: " + g_nickname + L"  (" + g_lang + L")\n"
                L"Game Execution Core: Disabled (UI Shell Only)",
                fReg, &brDim, RectF(368, 145, 680, 95), StringAlignmentNear, StringAlignmentNear);

            DrawTextBox(g, L"Formatting Options", fSub, &brMain, RectF(368, 265, 680, 34));
            DrawTextBox(g, L"Initialize Console will erase all purchased eShop titles, theme settings, and return to Initial Setup.",
                fReg, &brDim, RectF(368, 305, 660, 50), StringAlignmentNear, StringAlignmentNear);

            RectF rReset(368, 375, 360, 54);
            SolidBrush brRed(Color(255, 220, 38, 38));
            FillRoundRect(g, &brRed, rReset, 12.0f);
            SolidBrush brWhite(Color(255, 255, 255, 255));
            DrawTextBox(g, L"Initialize Console (Factory Reset)", fBold, &brWhite, rReset, StringAlignmentCenter);
            g_zones.push_back({ rReset, ACT_SET_RESET });
        }
        else if (g_settingsTab == 1) {
            DrawTextBox(g, L"Themes", fSub, &brMain, RectF(368, 100, 680, 34));

            RectF rBlack(368, 155, 320, 84);
            RectF rWhite(368, 258, 320, 84);

            SolidBrush brB(Color(255, 32, 36, 44));
            SolidBrush brW(Color(255, 245, 247, 250));
            FillRoundRect(g, &brB, rBlack, 12.0f);
            FillRoundRect(g, &brW, rWhite, 12.0f);

            Pen penSel(Color(255, 0, 205, 250), 4.0f);
            if (g_darkTheme) DrawRoundRect(g, &penSel, rBlack, 12.0f);
            else DrawRoundRect(g, &penSel, rWhite, 12.0f);

            SolidBrush brTxtW(Color(255, 255, 255, 255));
            SolidBrush brTxtB(Color(255, 25, 28, 34));
            DrawTextBox(g, L"Basic Black", fSub, &brTxtW, RectF(392, 155, 260, 84));
            DrawTextBox(g, L"Basic White", fSub, &brTxtB, RectF(392, 258, 260, 84));

            g_zones.push_back({ rBlack, ACT_SET_THEME_BLACK });
            g_zones.push_back({ rWhite, ACT_SET_THEME_WHITE });
        }
        else {
            DrawTextBox(g, L"Internet Settings", fSub, &brMain, RectF(368, 100, 680, 34));
            DrawTextBox(g, L"Connection Status: Connected\nNetwork Name: Home_WiFi_5G\nSecurity: WPA3-Personal\nIP Address: 192.168.1.142\nNAT Type: A",
                fReg, &brDim, RectF(368, 150, 600, 160), StringAlignmentNear, StringAlignmentNear);
        }

        DrawBottomBar(g, fReg, fBold, textMain, lineCol, L"[B / Esc] Return to HOME Menu");
    }

    void DrawErrorModal(Graphics& g, const Font& fTitle, const Font& fSub, const Font& fReg, const Font& fBold) {
        // Fundal intunecat peste ecranul curent
        SolidBrush brDimBg(Color(190, 10, 12, 16));
        g.FillRectangle(&brDimBg, 0.0f, 0.0f, 1104.0f, 640.0f);

        RectF rBox(232, 145, 640, 340);
        SolidBrush brBox(g_darkTheme ? Color(255, 42, 46, 56) : Color(255, 252, 252, 254));
        FillRoundRect(g, &brBox, rBox, 18.0f);

        Color textMain = g_darkTheme ? Color(255, 245, 247, 250) : Color(255, 28, 30, 36);
        Color textDim = g_darkTheme ? Color(255, 180, 190, 205) : Color(255, 90, 98, 110);
        SolidBrush brMain(textMain);
        SolidBrush brDim(textDim);

        DrawTextBox(g, g_modalCode, fSub, &brMain, RectF(268, 172, 568, 32));
        DrawTextBox(g, g_modalTitle, fBold, &brMain, RectF(268, 212, 568, 30));
        DrawTextBox(g, g_modalBody, fReg, &brDim, RectF(268, 252, 568, 125), StringAlignmentNear, StringAlignmentNear);

        Pen penSep(Color(90, 140, 150, 165), 1.5f);
        g.DrawLine(&penSep, 232.0f, 412.0f, 872.0f, 412.0f);

        RectF rOk(232, 414, 640, 70);
        SolidBrush brCyan(g_darkTheme ? Color(255, 0, 210, 255) : Color(255, 0, 130, 195));
        DrawTextBox(g, L"OK  [A / Enter]", fSub, &brCyan, rOk, StringAlignmentCenter);
        g_zones.push_back({ rOk, ACT_MODAL_CLOSE });
    }

    void RenderFrame(Graphics& g) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g_zones.clear();

        // Fundal ecran Switch 2
        Color bgCol = (g_screen == Screen::InitialSetup || g_darkTheme)
            ? Color(255, 26, 29, 36)
            : Color(255, 236, 239, 244);
        SolidBrush brBg(bgCol);
        g.FillRectangle(&brBg, 0.0f, 0.0f, 1104.0f, 640.0f);

        // Accente subtiri stanga/dreapta tip Joy-Con 2 (Cyan stanga, Coral-Red dreapta)
        SolidBrush brLeftJoy(Color(255, 0, 195, 235));
        SolidBrush brRightJoy(Color(255, 240, 65, 75));
        g.FillRectangle(&brLeftJoy, 0.0f, 0.0f, 8.0f, 640.0f);
        g.FillRectangle(&brRightJoy, 1096.0f, 0.0f, 8.0f, 640.0f);

        FontFamily ff(L"Segoe UI");
        Font fTitle(&ff, 26, FontStyleBold, UnitPixel);
        Font fSub(&ff, 19, FontStyleBold, UnitPixel);
        Font fBold(&ff, 16, FontStyleBold, UnitPixel);
        Font fReg(&ff, 15, FontStyleRegular, UnitPixel);

        if (g_screen == Screen::InitialSetup) {
            DrawInitialSetup(g, fTitle, fSub, fReg, fBold);
        }
        else if (g_screen == Screen::HomeMenu) {
            DrawHomeMenu(g, fTitle, fSub, fReg, fBold);
        }
        else if (g_screen == Screen::EShop) {
            DrawEShop(g, fTitle, fSub, fReg, fBold);
        }
        else if (g_screen == Screen::Settings) {
            DrawSettings(g, fTitle, fSub, fReg, fBold);
        }
        else if (g_screen == Screen::ErrorModal) {
            if (g_prevScreen == Screen::HomeMenu) DrawHomeMenu(g, fTitle, fSub, fReg, fBold);
            else if (g_prevScreen == Screen::EShop) DrawEShop(g, fTitle, fSub, fReg, fBold);
            else DrawSettings(g, fTitle, fSub, fReg, fBold);
            DrawErrorModal(g, fTitle, fSub, fReg, fBold);
        }
    }

    void LaunchSelectedGame() {
        std::vector<int> installedIndices;
        for (size_t i = 0; i < g_games.size(); ++i) {
            if (g_games[i].installed) installedIndices.push_back(static_cast<int>(i));
        }
        if (installedIndices.empty()) return;
        if (g_selectedTile >= static_cast<int>(installedIndices.size())) g_selectedTile = 0;

        const Game& gm = g_games[installedIndices[g_selectedTile]];
        OpenErrorModal(
            L"Error Code: 2155-8007",
            L"Unable to start software: " + gm.title,
            L"Platform: " + gm.platform + L"\n\n"
            L"The software could not be launched because this system is running in qlaunch UI-only mode without game runtime cores."
        );
    }

    void HandleAction(int act) {
        if (act == ACT_NONE) return;

        if (act == ACT_SETUP_LANG_RO) { g_lang = L"Romana"; }
        else if (act == ACT_SETUP_LANG_EN) { g_lang = L"English"; }
        else if (act >= ACT_SETUP_AVATAR_0 && act <= ACT_SETUP_AVATAR_3) { g_avatarIdx = act - ACT_SETUP_AVATAR_0; }
        else if (act == ACT_SETUP_NEXT) {
            if (g_setupStep < 3) {
                g_setupStep++;
            }
            else {
                g_screen = Screen::HomeMenu;
                SaveState();
            }
        }
        else if (act >= ACT_TILE_BASE && act < ACT_TILE_BASE + 50) {
            int clicked = act - ACT_TILE_BASE;
            if (g_selectedTile == clicked) {
                LaunchSelectedGame();
            }
            else {
                g_selectedTile = clicked;
            }
        }
        else if (act == ACT_DOCK_CHAT) {
            OpenErrorModal(L"GameChat (C Button)", L"GameChat Service Unavailable", L"Voice and screen-share chat requires an active Nintendo Switch Online session.");
        }
        else if (act == ACT_DOCK_NEWS) {
            OpenErrorModal(L"News Channel", L"Nintendo Switch 2 News", L"• Mario Kart World Direct highlights\n• System Update 20.1.0 is now available.");
        }
        else if (act == ACT_DOCK_ESHOP) {
            g_screen = Screen::EShop;
        }
        else if (act == ACT_DOCK_ALBUM) {
            OpenErrorModal(L"Album", L"No Screenshots or Videos", L"Captures taken with the Capture Button will appear here.");
        }
        else if (act == ACT_DOCK_CTRL) {
            OpenErrorModal(L"Controllers", L"Joy-Con 2 (L / R) Attached", L"Magnetic rail connection active. Battery: 100%.");
        }
        else if (act == ACT_DOCK_SETTINGS) {
            g_screen = Screen::Settings;
        }
        else if (act == ACT_DOCK_SLEEP) {
            OpenErrorModal(L"Sleep Mode", L"Console Entering Sleep Mode...", L"Press OK to wake Nintendo Switch 2.");
        }
        else if (act == ACT_BACK_HOME) {
            g_screen = Screen::HomeMenu;
        }
        else if (act >= ACT_ESHOP_BUY_BASE && act < ACT_ESHOP_BUY_BASE + static_cast<int>(g_games.size())) {
            int idx = act - ACT_ESHOP_BUY_BASE;
            if (g_games[idx].installed) {
                OpenErrorModal(L"Nintendo eShop", L"Already Purchased", g_games[idx].title + L" is already installed on your HOME Menu.");
            }
            else if (g_balance < g_games[idx].price) {
                OpenErrorModal(L"Error Code: 2813-0055", L"Insufficient Funds", L"You do not have enough eShop funds to purchase this title.");
            }
            else {
                g_balance -= g_games[idx].price;
                g_games[idx].installed = true;
                SaveState();
                OpenErrorModal(L"Nintendo eShop", L"Thank You for Your Purchase!", g_games[idx].title + L" has been downloaded and added to the HOME Menu.");
            }
        }
        else if (act == ACT_SET_TAB_SYS) { g_settingsTab = 0; }
        else if (act == ACT_SET_TAB_THEME) { g_settingsTab = 1; }
        else if (act == ACT_SET_TAB_NET) { g_settingsTab = 2; }
        else if (act == ACT_SET_THEME_BLACK) { g_darkTheme = true; SaveState(); }
        else if (act == ACT_SET_THEME_WHITE) { g_darkTheme = false; SaveState(); }
        else if (act == ACT_SET_RESET) {
            DoFactoryReset();
        }
        else if (act == ACT_MODAL_CLOSE) {
            g_screen = g_prevScreen;
        }

        InvalidateRect(g_hwnd, nullptr, FALSE);
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_CREATE:
            LoadState();
            SetTimer(hwnd, 1, 1000, nullptr); // Actualizeaza ceasul in timp real
            return 0;

        case WM_TIMER:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            // Double buffering pentru zero flicker
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
            HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

            Graphics g(memDC);
            RenderFrame(g);

            BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            float x = static_cast<float>(LOWORD(lParam));
            float y = static_cast<float>(HIWORD(lParam));
            for (int i = static_cast<int>(g_zones.size()) - 1; i >= 0; --i) {
                if (g_zones[i].rect.Contains(x, y)) {
                    HandleAction(g_zones[i].actionId);
                    return 0;
                }
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (g_screen == Screen::ErrorModal) {
                if (wParam == VK_RETURN || wParam == VK_ESCAPE || wParam == VK_SPACE) {
                    HandleAction(ACT_MODAL_CLOSE);
                }
                return 0;
            }
            if (g_screen == Screen::InitialSetup) {
                if (wParam == VK_RETURN) HandleAction(ACT_SETUP_NEXT);
                else if (g_setupStep == 2 && wParam >= '1' && wParam <= '4') {
                    HandleAction(ACT_SETUP_AVATAR_0 + static_cast<int>(wParam - '1'));
                }
                return 0;
            }
            if (g_screen == Screen::HomeMenu) {
                int count = 0;
                for (const auto& gm : g_games) if (gm.installed) count++;
                if (wParam == VK_RIGHT && count > 0) {
                    g_selectedTile = (g_selectedTile + 1) % count;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                else if (wParam == VK_LEFT && count > 0) {
                    g_selectedTile = (g_selectedTile - 1 + count) % count;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                else if (wParam == VK_RETURN) {
                    LaunchSelectedGame();
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (wParam == VK_ESCAPE || wParam == VK_BACK) {
                HandleAction(ACT_BACK_HOME);
                return 0;
            }
            break;
        }

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    GdiplusStartupInput gdiplusStartupInput;
    GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, nullptr);

    const wchar_t CLASS_NAME[] = L"NintendoSwitch2HorizonOS";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    RECT wr = { 0, 0, 1104, 640 };
    AdjustWindowRect(&wr, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    g_hwnd = CreateWindowExW(
        0, CLASS_NAME, L"Nintendo Switch 2 — Horizon OS (qlaunch)",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
        nullptr, nullptr, hInstance, nullptr);

    if (!g_hwnd) return 0;

    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    GdiplusShutdown(g_gdiplusToken);
    return 0;
}