/*
 * TREASURE HUNT - 32x32
 * Build (MSVC): cl /utf-8 /EHsc treasure_hunt.cpp
 * Build (gcc) : g++ -std=c++14 -o treasure_hunt treasure_hunt.cpp
 *
 * Rendering: only changed cells are redrawn -> zero flicker
 */

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include <iostream>
#include <sstream>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include "AllGames.h"
#include "CommonTypes.h"
namespace TreasureHuntStage {
    //-------------------------------------------
    // constants
    //-------------------------------------------
    const int GRID = 32;
    const int MIN_DIST = 9;
    const int VIEW_R = 7;
    const int VIEW_W = VIEW_R * 2 + 1;  // 15
    const int ARROW_LEN = 5;
    const int HINT_DIST = 2;

    //-------------------------------------------
    // ANSI
    //-------------------------------------------
#define RST        "\033[0m"
#define BOLD       "\033[1m"
#define DIM        "\033[2m"
#define FG_YELLOW  "\033[33m"
#define FG_WHITE   "\033[37m"
#define FG_GRAY    "\033[90m"
#define FG_LGREEN  "\033[92m"
#define FG_LYELLOW "\033[93m"
#define FG_LCYAN   "\033[96m"
#define BG_GREEN   "\033[48;5;22m"
#define BG_BLUE    "\033[48;5;17m"
#define HIDE_CUR   "\033[?25l"
#define SHOW_CUR   "\033[?25h"

// move cursor to 1-based row,col
    static void gotoxy(int row, int col) {
        std::cout << "\033[" << row << ";" << col << "H";
    }

    //-------------------------------------------
    // Linux raw mode
    //-------------------------------------------
#ifndef _WIN32
    static struct termios orig_termios;
    static void term_restore() { tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios); }
    static void term_raw() {
        struct termios r = orig_termios;
        r.c_lflag &= ~(ICANON | ECHO);
        r.c_cc[VMIN] = 1; r.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &r);
    }
#endif

    //-------------------------------------------
    // types
    //-------------------------------------------
    struct Pos { int x, y; };
    static bool operator==(Pos a, Pos b) { return a.x == b.x && a.y == b.y; }
    static bool operator!=(Pos a, Pos b) { return !(a == b); }

    //-------------------------------------------
    // game state
    //-------------------------------------------
    static Pos player, treasure, hint_pos;
    static Pos prev_player, prev_hint;
    static bool hint_reached = false;
    static int moves_count = 0;
    static bool found = false;

    static int manhattan(Pos a, Pos b) {
        return abs(a.x - b.x) + abs(a.y - b.y);
    }

    static Pos pick_hint() {
        std::vector<Pos> c;
        for (int dy = -HINT_DIST; dy <= HINT_DIST; dy++)
            for (int dx = -HINT_DIST; dx <= HINT_DIST; dx++) {
                if (abs(dx) + abs(dy) != HINT_DIST) continue;
                int hx = treasure.x + dx, hy = treasure.y + dy;
                if (hx < 0 || hx >= GRID || hy < 0 || hy >= GRID) continue;
                c.push_back({ hx,hy });
            }
        return c[rand() % (int)c.size()];
    }

    //-------------------------------------------
    // layout constants (1-based terminal rows/cols)
    //-------------------------------------------
    // Row offsets (1-based):
    //  1-3  : title box
    //  4    : status line
    //  5    : blank
    //  6    : arrow top border
    //  7    : arrow row
    //  8    : arrow bottom border
    //  9    : arrow labels
    //  10   : warp info
    //  11   : blank
    //  12   : coord bar
    //  13   : map top border
    //  14 .. 14+VIEW_W-1 : map rows  (14..28)
    //  14+VIEW_W          : map bottom border  (29)
    //  14+VIEW_W+1        : blank (30)
    //  14+VIEW_W+2        : controls (31)

    const int ROW_STATUS = 4;
    const int ROW_ARR_MID = 7;
    const int ROW_WARP = 10;
    const int ROW_MAP_TOP = 14;   // first actual map data row
    const int COL_MAP_START = 6;  // col where map cells start (after "     |")

    //-------------------------------------------
    // arrow helpers
    //-------------------------------------------
    struct Arrow { int dx, dy; char sym; };

    static void to_4dir(int rx, int ry, int& dx, int& dy) {
        if (rx == 0 && ry == 0) { dx = 0; dy = 0; return; }
        if (abs(rx) >= abs(ry)) { dx = (rx > 0 ? 1 : -1); dy = 0; }
        else { dx = 0; dy = (ry > 0 ? 1 : -1); }
    }
    static char dir_char(int dx, int dy) {
        if (dy < 0)return '^';
        if (dy > 0)return 'v';
        if (dx < 0)return '<';
        if (dx > 0)return '>';
        return '?';
    }
    static std::vector<Arrow> compute_arrows() {
        std::vector<Arrow> arr;
        if (hint_reached) {
            for (int i = 0; i < ARROW_LEN; i++) arr.push_back({ 0,0,'?' });
            return arr;
        }
        Pos cur = player;
        for (int i = 0; i < ARROW_LEN; i++) {
            int rx = hint_pos.x - cur.x, ry = hint_pos.y - cur.y;
            int dx, dy; to_4dir(rx, ry, dx, dy);
            arr.push_back({ dx,dy,dir_char(dx,dy) });
            cur.x = std::max<int>(0, std::min<int>(GRID - 1, cur.x + dx));
            cur.y = std::max<int>(0, std::min<int>(GRID - 1, cur.y + dy));
        }
        return arr;
    }

    //-------------------------------------------
    // what a single map cell looks like
    //-------------------------------------------
    static std::string cell_str(int wx, int wy, int vx, int vy) {
        // wx,wy = viewport-local indices (0-based)
        int gx = vx + wx, gy = vy + wy;
        if (gx < 0 || gx >= GRID || gy < 0 || gy >= GRID)
            return std::string(FG_GRAY) + DIM + "##" + RST;
        Pos p = { gx,gy };
        if (p == player)
            return std::string(BOLD) + BG_GREEN + FG_LGREEN + "@ " + RST;
        if (p == hint_pos && !hint_reached)
            return std::string(BOLD) + BG_BLUE + FG_LCYAN + "* " + RST;
        return std::string(FG_GRAY) + DIM + ((gx + gy) % 2 == 0 ? ". " : "  ") + RST;
    }

    //-------------------------------------------
    // draw ONE map cell at viewport position wx,wy
    //-------------------------------------------
    static void draw_cell(int wx, int wy, int vx, int vy) {
        int row = ROW_MAP_TOP + wy;
        int col = COL_MAP_START + wx * 2;
        gotoxy(row, col);
        std::cout << cell_str(wx, wy, vx, vy);
    }

    //-------------------------------------------
    // full initial draw (called once per game)
    //-------------------------------------------
    static void full_draw() {
        // clear screen
#ifdef _WIN32
        system("cls");
#else
        std::cout << "\033[2J";
#endif
        std::cout << HIDE_CUR;
        gotoxy(1, 1);

        // title
        std::cout
            << BOLD << FG_YELLOW
            << "+===========================================+\n"
            << "|       T R E A S U R E   H U N T          |\n"
            << "+===========================================+\n"
            << RST;

        // status (row 4)
        gotoxy(ROW_STATUS, 1);
        std::cout << FG_GRAY
            << "  pos:(" << player.x + 1 << "," << player.y + 1 << ")"
            << "  moves:" << moves_count
            << "  dist:" << manhattan(player, treasure)
            << "          " << RST;

        // blank row 5
        gotoxy(5, 1); std::cout << "";

        // arrow box
        // top border row 6
        gotoxy(6, 1);
        std::cout << "  " << FG_GRAY << "+";
        for (int i = 0; i < ARROW_LEN; i++)
            std::cout << "-------" << (i < ARROW_LEN - 1 ? "+" : "");
        std::cout << "+" << RST;

        // arrow row 7
        auto arrows = compute_arrows();
        gotoxy(ROW_ARR_MID, 1);
        std::cout << "  " << FG_GRAY << "|" << RST;
        for (int i = 0; i < ARROW_LEN; i++) {
            if (i == ARROW_LEN - 1)
                std::cout << BOLD << FG_LCYAN << "   " << arrows[i].sym << "   " << RST;
            else
                std::cout << BOLD << FG_LYELLOW << "   " << arrows[i].sym << "   " << RST;
            std::cout << FG_GRAY << "|" << RST;
        }

        // bottom border row 8
        gotoxy(8, 1);
        std::cout << "  " << FG_GRAY << "+";
        for (int i = 0; i < ARROW_LEN; i++)
            std::cout << "-------" << (i < ARROW_LEN - 1 ? "+" : "");
        std::cout << "+" << RST;

        // labels row 9
        gotoxy(9, 1);
        std::cout << "  ";
        for (int i = 0; i < ARROW_LEN; i++) {
            if (i == ARROW_LEN - 1)
                std::cout << FG_LCYAN << " [WARP]  " << RST;
            else
                std::cout << FG_GRAY << "  step" << i + 1 << "   " << RST;
        }

        // warp info row 10
        gotoxy(ROW_WARP, 1);
        std::cout << FG_GRAY
            << "  [H] warp to hint ("
            << hint_pos.x + 1 << "," << hint_pos.y + 1 << ")     "
            << RST;

        // blank row 11
        gotoxy(11, 1); std::cout << "";

        // map coord bar row 12
        int vx = player.x - VIEW_R;
        int vy = player.y - VIEW_R;
        gotoxy(12, 1);
        std::cout << "     ";
        for (int x = vx; x <= vx + VIEW_R * 2; x++) {
            if (x < 0 || x >= GRID) { std::cout << "  "; continue; }
            if ((x + 1) % 4 == 0) {
                char buf[5]; snprintf(buf, sizeof(buf), "%2d", x + 1);
                std::cout << FG_GRAY << buf << RST;
            }
            else std::cout << "  ";
        }

        // map top border row 13
        gotoxy(13, 1);
        std::cout << "     " << FG_GRAY << "+";
        for (int x = vx; x <= vx + VIEW_R * 2; x++)
            std::cout << (x < 0 || x >= GRID ? "  " : "--");
        std::cout << "+" << RST;

        // map rows 14..28
        for (int wy = 0; wy < VIEW_W; wy++) {
            int gy = vy + wy;
            int row = ROW_MAP_TOP + wy;
            // left coord
            gotoxy(row, 1);
            if (gy >= 0 && gy < GRID && (gy + 1) % 4 == 0) {
                char buf[5]; snprintf(buf, sizeof(buf), "%3d", gy + 1);
                std::cout << FG_GRAY << buf << RST << "  ";
            }
            else std::cout << "     ";
            std::cout << FG_GRAY << "|" << RST;

            // cells
            for (int wx = 0; wx < VIEW_W; wx++)
                std::cout << cell_str(wx, wy, vx, vy);

            // right border + coord
            std::cout << FG_GRAY << "|" << RST;
            if (gy >= 0 && gy < GRID && (gy + 1) % 4 == 0) {
                char buf[5]; snprintf(buf, sizeof(buf), " %d", gy + 1);
                std::cout << FG_GRAY << buf << RST;
            }
        }

        // map bottom border row 29
        int bot_row = ROW_MAP_TOP + VIEW_W;
        gotoxy(bot_row, 1);
        std::cout << "     " << FG_GRAY << "+";
        for (int x = vx; x <= vx + VIEW_R * 2; x++)
            std::cout << (x < 0 || x >= GRID ? "  " : "--");
        std::cout << "+" << RST;

        // controls row 31
        gotoxy(bot_row + 2, 1);
        std::cout << FG_GRAY
            << "  move: arrow/WASD   warp: H   quit: Q  "
            << RST;

        std::cout << SHOW_CUR;
        std::cout.flush();
    }

    //-------------------------------------------
    // partial update: only redraw what changed
    //-------------------------------------------
    static void partial_update(Pos old_player, Pos old_hint) {
        std::cout << HIDE_CUR;

        int vx = player.x - VIEW_R;
        int vy = player.y - VIEW_R;
        int old_vx = old_player.x - VIEW_R;
        int old_vy = old_player.y - VIEW_R;

        bool viewport_shifted = (vx != old_vx || vy != old_vy);

        if (viewport_shifted) {
            // viewport moved -> redraw entire map + coord bars
            // coord bar row 12
            gotoxy(12, 1);
            std::cout << "     ";
            for (int x = vx; x <= vx + VIEW_R * 2; x++) {
                if (x < 0 || x >= GRID) { std::cout << "  "; continue; }
                if ((x + 1) % 4 == 0) {
                    char buf[5]; snprintf(buf, sizeof(buf), "%2d", x + 1);
                    std::cout << FG_GRAY << buf << RST;
                }
                else std::cout << "  ";
            }
            // map top border
            gotoxy(13, 1);
            std::cout << "     " << FG_GRAY << "+";
            for (int x = vx; x <= vx + VIEW_R * 2; x++)
                std::cout << (x < 0 || x >= GRID ? "  " : "--");
            std::cout << "+" << RST;
            // all map rows
            for (int wy = 0; wy < VIEW_W; wy++) {
                int gy = vy + wy;
                int row = ROW_MAP_TOP + wy;
                gotoxy(row, 1);
                if (gy >= 0 && gy < GRID && (gy + 1) % 4 == 0) {
                    char buf[5]; snprintf(buf, sizeof(buf), "%3d", gy + 1);
                    std::cout << FG_GRAY << buf << RST << "  ";
                }
                else std::cout << "     ";
                std::cout << FG_GRAY << "|" << RST;
                for (int wx = 0; wx < VIEW_W; wx++)
                    std::cout << cell_str(wx, wy, vx, vy);
                std::cout << FG_GRAY << "|" << RST;
                if (gy >= 0 && gy < GRID && (gy + 1) % 4 == 0) {
                    char buf[5]; snprintf(buf, sizeof(buf), " %d", gy + 1);
                    std::cout << FG_GRAY << buf << RST;
                }
            }
            // bottom border
            gotoxy(ROW_MAP_TOP + VIEW_W, 1);
            std::cout << "     " << FG_GRAY << "+";
            for (int x = vx; x <= vx + VIEW_R * 2; x++)
                std::cout << (x < 0 || x >= GRID ? "  " : "--");
            std::cout << "+" << RST;
        }
        else {
            // viewport same -> redraw only touched cells
            auto redraw = [&](Pos p) {
                int wx = p.x - vx;
                int wy = p.y - vy;
                if (wx >= 0 && wx < VIEW_W && wy >= 0 && wy < VIEW_W)
                    draw_cell(wx, wy, vx, vy);
                };
            redraw(old_player);
            redraw(old_hint);
            redraw(player);
            redraw(hint_pos);
        }

        // status line
        gotoxy(ROW_STATUS, 1);
        std::cout << FG_GRAY
            << "  pos:(" << player.x + 1 << "," << player.y + 1 << ")"
            << "  moves:" << moves_count
            << "  dist:" << manhattan(player, treasure)
            << "          " << RST;

        // arrow row (direction may have changed)
        auto arrows = compute_arrows();
        gotoxy(ROW_ARR_MID, 1);
        std::cout << "  " << FG_GRAY << "|" << RST;
        for (int i = 0; i < ARROW_LEN; i++) {
            if (i == ARROW_LEN - 1)
                std::cout << BOLD << FG_LCYAN << "   " << arrows[i].sym << "   " << RST;
            else
                std::cout << BOLD << FG_LYELLOW << "   " << arrows[i].sym << "   " << RST;
            std::cout << FG_GRAY << "|" << RST;
        }

        std::cout << SHOW_CUR;
        std::cout.flush();
    }

    //-------------------------------------------
    // show clear screen
    //-------------------------------------------
    static void show_clear() {
#ifdef _WIN32
        system("cls");
#else
        std::cout << "\033[2J\033[H";
#endif
        std::cout << "\n\n"
            << BOLD << FG_YELLOW
            << "  +====================================+\n"
            << "  |                                    |\n"
            << "  |      *   C L E A R !   *           |\n"
            << "  |                                    |\n"
            << "  +====================================+\n" << RST;
        std::cout << "\n"
            << FG_LCYAN << "  treasure was at (" << treasure.x + 1 << "," << treasure.y + 1 << ")\n"
            << FG_WHITE << "  total moves : " << BOLD << moves_count << RST << "\n\n"
            << FG_GRAY << "  [R] play again   [Q] next\n" << RST;
        std::cout.flush();
    }

    //-------------------------------------------
    // input
    //-------------------------------------------
    static int read_key() {
#ifdef _WIN32
        int c = _getch();
        if (c == 0 || c == 224) {
            int c2 = _getch();
            if (c2 == 72)return'U';
            if (c2 == 80)return'D';
            if (c2 == 75)return'L';
            if (c2 == 77)return'R';
        }
        return c;
#else
        int c = (unsigned char)getchar();
        if (c == 27) {
            int a = (unsigned char)getchar();
            int b = (unsigned char)getchar();
            if (a == '[') {
                if (b == 'A')return'U';
                if (b == 'B')return'D';
                if (b == 'C')return'R';
                if (b == 'D')return'L';
            }
        }
        return c;
#endif
    }

    //-------------------------------------------
    // main
    //-------------------------------------------
    StageSummary RunTreasureHuntStage() {
#ifdef _WIN32
        SetConsoleOutputCP(65001);
        SetConsoleCP(65001);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD dwMode = 0;
        GetConsoleMode(hOut, &dwMode);
        SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
        tcgetattr(STDIN_FILENO, &orig_termios);
        atexit(term_restore);
        term_raw();
#endif

        srand((unsigned)time(nullptr));

        // init
        player = { 0,0 };
        moves_count = 0; found = false;
        do { treasure.x = rand() % GRID; treasure.y = rand() % GRID; } while (manhattan(player, treasure) < MIN_DIST);
        hint_pos = pick_hint(); hint_reached = false;
        prev_player = player; prev_hint = hint_pos;

        full_draw();

        for (;;) {
            int key = read_key();

            if (found) {
                if (key == 'r' || key == 'R') {
                    player = { 0,0 }; moves_count = 0; found = false;
                    do { treasure.x = rand() % GRID; treasure.y = rand() % GRID; } while (manhattan(player, treasure) < MIN_DIST);
                    hint_pos = pick_hint(); hint_reached = false;
                    prev_player = player; prev_hint = hint_pos;
                    full_draw();
                }
                else if (key == 'q' || key == 'Q') break;
                continue;
            }

            Pos op = player, oh = hint_pos;
            bool moved = false;

            switch (key) {
            case'U':case'w':case'W':
                if (player.y > 0) { player.y--; moves_count++; moved = true; } break;
            case'D':case's':case'S':
                if (player.y < GRID - 1) { player.y++; moves_count++; moved = true; } break;
            case'L':case'a':case'A':
                if (player.x > 0) { player.x--; moves_count++; moved = true; } break;
            case'R':case'd':
                if (player.x < GRID - 1) { player.x++; moves_count++; moved = true; } break;
            case'h':case'H':
                player = hint_pos; hint_reached = true; moves_count++; moved = true; break;
            case'q':case'Q': goto quit;
            }

            if (moved) {
                if (player == treasure) { found = true; show_clear(); continue; }
                if (!hint_reached && player == hint_pos) hint_reached = true;
                partial_update(op, oh);
                prev_player = player; prev_hint = hint_pos;
            }
        }
    quit:
#ifndef _WIN32
        term_restore();
#endif
        std::cout << SHOW_CUR;
#ifdef _WIN32
        system("cls");
#endif
        std::cout << "bye!\n";

        StageSummary out;
        out.stageName = L"Treasure Hunt";
        out.result = StageResultType::Clear; // 실패 조건 있으면 GameOver로
        out.score = 0;       // 있으면 실제 점수 반영
        out.maxCombo = 0;
        out.miss = 0;
        return out;
    }
}