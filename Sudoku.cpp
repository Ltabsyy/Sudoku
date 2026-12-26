// ============================================================================
//  数独 · Sudoku
//  使用 EGE (Easy Graphics Engine) 编写的完整数独游戏。
//
//  特性：
//    · 随机生成完整终盘，再挖空并检查唯一解
//    · 四档难度、计时、错误统计、提示、撤销
//    · 候选数笔记、同值/同行/同列/同宫高亮、冲突提示
//    · 键盘与鼠标双操作，自适应 DPI
//
//  编译（MinGW + EGE）：
//    g++ Sudoku.cpp -o Sudoku.exe -std=c++17 -O2 -mwindows ^
//        -lgraphics -luuid -lmsimg32 -lgdi32 -limm32 -lole32 -loleaut32 ^
//        -lwinmm -lgdiplus -static
// ============================================================================

#include <graphics.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
//  基础常量与配色
// ---------------------------------------------------------------------------

using Clock = std::chrono::steady_clock;
uint64_t TickMillis() {
#ifdef _WIN32
    return GetTickCount64();
#else
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count());
#endif
}

constexpr int kW = 1500;
constexpr int kH = 930;

constexpr int kCell = 74;
constexpr int kBoardSize = kCell * 9;
constexpr int kBoardX = 80;
constexpr int kBoardY = 140;

constexpr int kCardX = 56;
constexpr int kCardY = 116;
constexpr int kCardSize = 714;

constexpr int kPanelX = 812;
constexpr int kPanelY = 116;
constexpr int kPanelW = 632;
constexpr int kPanelH = 714;

constexpr int kInnerX = 848;
constexpr int kInnerW = 560;

const wchar_t* const kUiFont = L"Microsoft YaHei UI";
const wchar_t* const kNumFont = L"Segoe UI";

color_t Col(int r, int g, int b) { return EGERGB(r, g, b); }

const color_t kBg           = Col(245, 247, 251);
const color_t kSurface      = Col(255, 255, 255);
const color_t kInk          = Col(31, 41, 58);
const color_t kInkSoft      = Col(55, 65, 81);
const color_t kMuted        = Col(108, 119, 138);
const color_t kMutedLight   = Col(137, 147, 163);
const color_t kLine         = Col(226, 231, 240);
const color_t kLineSoft     = Col(238, 241, 246);

const color_t kAccent       = Col(77, 99, 230);
const color_t kAccentHover  = Col(93, 114, 240);
const color_t kAccentDeep   = Col(58, 77, 194);
const color_t kAccentSoft   = Col(237, 241, 255);
const color_t kAccentBorder = Col(199, 210, 250);

const color_t kCellPeer     = Col(248, 250, 255);
const color_t kCellSame     = Col(226, 232, 255);
const color_t kCellSelect   = Col(218, 225, 255);
const color_t kError        = Col(213, 73, 73);
const color_t kErrorBg      = Col(255, 238, 238);
const color_t kHint         = Col(193, 119, 25);
const color_t kHintBg       = Col(255, 246, 230);

const color_t kGiven        = Col(34, 46, 66);
const color_t kUser         = Col(61, 89, 219);
const color_t kNote         = Col(118, 130, 151);

// ---------------------------------------------------------------------------
//  几何辅助
// ---------------------------------------------------------------------------

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    int right() const { return x + w; }
    int bottom() const { return y + h; }
    bool contains(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

bool Hovered(const Rect& r, int mx, int my) { return r.contains(mx, my); }

void FillRound(const Rect& r, float radius, color_t c) {
    setfillcolor(c);
    ege_fillroundrect(static_cast<float>(r.x), static_cast<float>(r.y),
                      static_cast<float>(r.w), static_cast<float>(r.h), radius);
}

void StrokeRound(const Rect& r, float radius, color_t c, float width = 1.0f) {
    setlinewidth(width);
    setcolor(c);
    ege_roundrect(static_cast<float>(r.x), static_cast<float>(r.y),
                  static_cast<float>(r.w), static_cast<float>(r.h), radius);
}

void FillRect(const Rect& r, color_t c) {
    setfillcolor(c);
    ege_fillrect(static_cast<float>(r.x), static_cast<float>(r.y),
                 static_cast<float>(r.w), static_cast<float>(r.h));
}

void HLine(int x1, int x2, int y, color_t c, float width = 1.0f) {
    setlinewidth(width);
    setcolor(c);
    ege_line(static_cast<float>(x1), static_cast<float>(y),
             static_cast<float>(x2), static_cast<float>(y));
}

// ---------------------------------------------------------------------------
//  字体与文字
// ---------------------------------------------------------------------------

void UseFont(int size, int weight, const wchar_t* face) {
    struct FontCache {
        int size = -1;
        int weight = -1;
        std::wstring face;
    };
    static FontCache cache;

    if (cache.size == size && cache.weight == weight && cache.face == face) {
        return;
    }

#ifdef _WIN32
    setfont(size, 0, face, 0, 0, weight, false, false, false,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE);
#else
    setfont(size, 0, face, 0, 0, weight, false, false, false);
#endif
    cache.size = size;
    cache.weight = weight;
    cache.face = face;
}

int TextW(const std::wstring& text, int size, int weight,
          const wchar_t* face = kUiFont) {
    UseFont(size, weight, face);
    return textwidth(text.c_str());
}

void DrawText(int x, int y, const std::wstring& text, int size, color_t color,
              int weight = 400, const wchar_t* face = kUiFont) {
    UseFont(size, weight, face);
    settextcolor(color);
    outtextxy(x, y, text.c_str());
}

void DrawTextCenter(int cx, int cy, const std::wstring& text, int size,
                    color_t color, int weight = 400,
                    const wchar_t* face = kUiFont) {
    UseFont(size, weight, face);
    const int tw = textwidth(text.c_str());
    const int th = textheight(text.c_str());
    settextcolor(color);
    outtextxy(cx - tw / 2, cy - th / 2, text.c_str());
}

void DrawTextRight(int right, int y, const std::wstring& text, int size,
                   color_t color, int weight = 400,
                   const wchar_t* face = kUiFont) {
    const int tw = TextW(text, size, weight, face);
    DrawText(right - tw, y, text, size, color, weight, face);
}

// ---------------------------------------------------------------------------
//  通用界面组件
// ---------------------------------------------------------------------------

enum class ButtonStyle { Primary, Light, Selected, Ghost };

void DrawButton(const Rect& r, const std::wstring& label, ButtonStyle style,
                bool hover, bool disabled = false, int textSize = 18) {
    const float radius = 13.0f;

    if (disabled) {
        FillRound(r, radius, Col(246, 248, 251));
        StrokeRound(r, radius, Col(235, 239, 245), 1.0f);
        DrawTextCenter(r.x + r.w / 2, r.y + r.h / 2 + 1, label, textSize,
                       Col(183, 191, 203), 500);
        return;
    }

    switch (style) {
        case ButtonStyle::Primary:
            FillRound(Rect{r.x, r.y + 3, r.w, r.h}, radius, Col(211, 218, 244));
            FillRound(r, radius, hover ? kAccentHover : kAccent);
            DrawTextCenter(r.x + r.w / 2, r.y + r.h / 2 + 1, label, textSize,
                           Col(255, 255, 255), 600);
            break;
        case ButtonStyle::Light:
            FillRound(r, radius, hover ? kAccentSoft : kSurface);
            StrokeRound(r, radius, hover ? kAccentBorder : kLine, 1.0f);
            DrawTextCenter(r.x + r.w / 2, r.y + r.h / 2 + 1, label, textSize,
                           hover ? kAccent : kInkSoft, 500);
            break;
        case ButtonStyle::Selected:
            FillRound(r, radius, kAccentSoft);
            StrokeRound(r, radius, kAccentBorder, 1.2f);
            DrawTextCenter(r.x + r.w / 2, r.y + r.h / 2 + 1, label, textSize,
                           kAccent, 600);
            break;
        case ButtonStyle::Ghost:
            if (hover) {
                FillRound(r, radius, Col(238, 242, 249));
            }
            DrawTextCenter(r.x + r.w / 2, r.y + r.h / 2 + 1, label, textSize,
                           kMuted, 500);
            break;
    }
}

void DrawCard(const Rect& r, float radius, bool shadow = true) {
    if (shadow) {
        FillRound(Rect{r.x, r.y + 10, r.w, r.h}, radius, Col(230, 234, 243));
    }
    FillRound(r, radius, kSurface);
    StrokeRound(r, radius, Col(231, 235, 243), 1.0f);
}

void DrawPauseBars(int cx, int cy, color_t c, int height = 18) {
    const float barW = static_cast<float>(height) * 0.28f;
    const float gap = barW * 0.6f;
    setfillcolor(c);
    ege_fillroundrect(static_cast<float>(cx) - barW - gap,
                      static_cast<float>(cy - height / 2), barW,
                      static_cast<float>(height), barW * 0.45f);
    ege_fillroundrect(static_cast<float>(cx) + gap,
                      static_cast<float>(cy - height / 2), barW,
                      static_cast<float>(height), barW * 0.45f);
}

void DrawClockIcon(int cx, int cy, color_t c) {
    setlinewidth(2.2f);
    setcolor(c);
    ege_circle(static_cast<float>(cx), static_cast<float>(cy), 10.0f);
    ege_line(static_cast<float>(cx), static_cast<float>(cy),
             static_cast<float>(cx), static_cast<float>(cy - 6.0f));
    ege_line(static_cast<float>(cx), static_cast<float>(cy),
             static_cast<float>(cx + 5.0f), static_cast<float>(cy + 2.6f));
}

void DrawAlertIcon(int cx, int cy, color_t c) {
    setlinewidth(2.2f);
    setcolor(c);
    ege_circle(static_cast<float>(cx), static_cast<float>(cy), 10.0f);
    ege_line(static_cast<float>(cx), static_cast<float>(cy - 5.0f),
             static_cast<float>(cx), static_cast<float>(cy + 1.5f));
    setfillcolor(c);
    ege_fillcircle(static_cast<float>(cx), static_cast<float>(cy + 6.2f), 1.7f);
}

// ---------------------------------------------------------------------------
//  难度
// ---------------------------------------------------------------------------

struct LevelInfo {
    const wchar_t* name;
    const wchar_t* desc;
    int holes;
    color_t color;
    color_t soft;
};

const LevelInfo kLevels[4] = {
    {L"简单", L"轻松热身，适合初次上手", 36, Col(38, 148, 102), Col(234, 248, 241)},
    {L"中等", L"经典难度，需要一些推理", 45, Col(77, 99, 230), Col(237, 241, 255)},
    {L"困难", L"多步推演，挑战观察力", 52, Col(196, 127, 32), Col(255, 246, 230)},
    {L"专家", L"极限烧脑，留给真正的高手", 56, Col(205, 74, 74), Col(255, 239, 239)},
};

// ---------------------------------------------------------------------------
//  随机工具
// ---------------------------------------------------------------------------

std::mt19937 gRng(static_cast<unsigned int>(
    std::random_device{}() ^ static_cast<unsigned int>(TickMillis())));

int RandomInt(int lo, int hi) {
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(gRng);
}

template <typename T>
void ShuffleArray(T* data, int count) {
    if (count > 1) {
        std::shuffle(data, data + count, gRng);
    }
}

// ---------------------------------------------------------------------------
//  数独求解 / 生成
// ---------------------------------------------------------------------------
//
//  棋盘使用一维数组，索引 = row * 9 + col。
//  求解使用位掩码 + 最少候选数优先（MRV），可在生成唯一解题目时快速判重。
//

constexpr int kAllDigits = 0x3FE;  // 二进制位 1..9

class SudokuSolver {
public:
    SudokuSolver(const std::array<int, 81>& grid, int limit)
        : limit_(limit) {
        for (int r = 0; r < 9; ++r) {
            rows_[r] = cols_[r] = boxes_[r] = 0;
        }
        for (int i = 0; i < 81; ++i) {
            board_[i] = grid[i];
            if (board_[i] != 0) {
                const int bit = 1 << board_[i];
                rows_[i / 9] |= bit;
                cols_[i % 9] |= bit;
                boxes_[Box(i)] |= bit;
            }
        }
    }

    int Solve(std::array<int, 81>* firstSolution) {
        solutions_ = 0;
        first_ = firstSolution;
        Search();
        return solutions_;
    }

private:
    static int Box(int idx) { return (idx / 27) * 3 + (idx % 9) / 3; }

    bool Search() {
        int best = -1;
        int bestMask = 0;
        int bestCount = 10;

        for (int i = 0; i < 81; ++i) {
            if (board_[i] != 0) {
                continue;
            }
            const int used = rows_[i / 9] | cols_[i % 9] | boxes_[Box(i)];
            const int mask = kAllDigits & ~used;
            const int count = __builtin_popcount(static_cast<unsigned int>(mask));
            if (count == 0) {
                return false;
            }
            if (count < bestCount) {
                bestCount = count;
                best = i;
                bestMask = mask;
                if (count == 1) {
                    break;
                }
            }
        }

        if (best == -1) {
            ++solutions_;
            if (solutions_ == 1 && first_ != nullptr) {
                for (int i = 0; i < 81; ++i) {
                    (*first_)[i] = board_[i];
                }
            }
            return solutions_ >= limit_;
        }

        const int r = best / 9;
        const int c = best % 9;
        const int b = Box(best);
        while (bestMask != 0) {
            const int low = bestMask & -bestMask;
            // 掩码中第 n 位直接对应数字 n（bit 1..9）。
            const int n = __builtin_ctz(static_cast<unsigned int>(low));
            bestMask &= bestMask - 1;

            const int bit = 1 << n;
            board_[best] = n;
            rows_[r] |= bit;
            cols_[c] |= bit;
            boxes_[b] |= bit;

            if (Search()) {
                return true;
            }

            board_[best] = 0;
            rows_[r] &= ~bit;
            cols_[c] &= ~bit;
            boxes_[b] &= ~bit;
        }
        return false;
    }

    int board_[81]{};
    int rows_[9]{};
    int cols_[9]{};
    int boxes_[9]{};
    int limit_ = 2;
    int solutions_ = 0;
    std::array<int, 81>* first_ = nullptr;
};

int CountSolutions(const std::array<int, 81>& grid, int limit) {
    SudokuSolver solver(grid, limit);
    return solver.Solve(nullptr);
}

bool FillFullRec(std::array<int, 81>& grid, int pos, int rows[9], int cols[9],
                 int boxes[9]) {
    if (pos == 81) {
        return true;
    }

    const int r = pos / 9;
    const int c = pos % 9;
    const int b = (r / 3) * 3 + c / 3;
    const int used = rows[r] | cols[c] | boxes[b];

    int candidates[9];
    int count = 0;
    for (int n = 1; n <= 9; ++n) {
        if ((used & (1 << n)) == 0) {
            candidates[count++] = n;
        }
    }
    ShuffleArray(candidates, count);

    for (int i = 0; i < count; ++i) {
        const int n = candidates[i];
        const int bit = 1 << n;
        grid[pos] = n;
        rows[r] |= bit;
        cols[c] |= bit;
        boxes[b] |= bit;

        if (FillFullRec(grid, pos + 1, rows, cols, boxes)) {
            return true;
        }

        grid[pos] = 0;
        rows[r] &= ~bit;
        cols[c] &= ~bit;
        boxes[b] &= ~bit;
    }
    return false;
}

std::array<int, 81> GenerateFullGrid() {
    std::array<int, 81> grid{};
    int rows[9]{};
    int cols[9]{};
    int boxes[9]{};
    FillFullRec(grid, 0, rows, cols, boxes);
    return grid;
}

struct GeneratedPuzzle {
    std::array<int, 81> puzzle{};
    std::array<int, 81> solution{};
    int holes = 0;
};

GeneratedPuzzle GeneratePuzzle(int level) {
    const int target = kLevels[level].holes;
    std::vector<int> order(81);
    std::iota(order.begin(), order.end(), 0);

    GeneratedPuzzle best;
    best.holes = -1;

    // 随机挖空偶尔会停在比目标略高的提示数上（专家难度尤其明显）。
    // 多生成几次并取空格最多的一次，通常第一次就能达到目标。
    for (int attempt = 0; attempt < 4; ++attempt) {
        GeneratedPuzzle result;
        result.solution = GenerateFullGrid();
        result.puzzle = result.solution;

        // 每轮重新打乱挖空顺序；如果本轮还能继续挖，就再来一轮，
        // 这样在保证唯一解的前提下尽可能接近目标空格数。
        bool progress = true;
        while (result.holes < target && progress) {
            progress = false;
            ShuffleArray(order.data(), static_cast<int>(order.size()));

            for (int idx : order) {
                if (result.holes >= target) {
                    break;
                }
                if (result.puzzle[idx] == 0) {
                    continue;
                }

                const int backup = result.puzzle[idx];
                result.puzzle[idx] = 0;

                if (CountSolutions(result.puzzle, 2) == 1) {
                    ++result.holes;
                    progress = true;
                } else {
                    result.puzzle[idx] = backup;
                }
            }
        }

        if (result.holes > best.holes) {
            best = result;
        }
        if (result.holes >= target) {
            break;
        }
    }

    return best;
}

// ---------------------------------------------------------------------------
//  计时器
// ---------------------------------------------------------------------------

class GameTimer {
public:
    void Reset() {
        accumulatedMs_ = 0;
        running_ = false;
        start_ = Clock::now();
    }

    void Start() {
        if (!running_) {
            start_ = Clock::now();
            running_ = true;
        }
    }

    void Stop() {
        if (running_) {
            accumulatedMs_ += std::chrono::duration_cast<std::chrono::milliseconds>(
                                  Clock::now() - start_)
                                  .count();
            running_ = false;
        }
    }

    long long ElapsedMs() const {
        long long total = accumulatedMs_;
        if (running_) {
            total += std::chrono::duration_cast<std::chrono::milliseconds>(
                         Clock::now() - start_)
                         .count();
        }
        return total;
    }

private:
    long long accumulatedMs_ = 0;
    bool running_ = false;
    Clock::time_point start_{};
};

std::wstring FormatTime(long long ms) {
    if (ms < 0) {
        ms = 0;
    }
    const long long totalSeconds = ms / 1000;
    const long long hours = totalSeconds / 3600;
    const long long minutes = (totalSeconds / 60) % 60;
    const long long seconds = totalSeconds % 60;

    wchar_t buffer[32];
    if (hours > 0) {
        std::swprintf(buffer, 32, L"%lld:%02lld:%02lld", hours, minutes, seconds);
    } else {
        std::swprintf(buffer, 32, L"%02lld:%02lld", minutes, seconds);
    }
    return std::wstring(buffer);
}

// ---------------------------------------------------------------------------
//  游戏状态
// ---------------------------------------------------------------------------

struct Snapshot {
    std::array<int, 81> value{};
    std::array<uint16_t, 81> notes{};
    std::array<uint8_t, 81> hinted{};
    int mistakes = 0;
    int hints = 0;
};

struct SudokuGame {
    std::array<int, 81> puzzle{};
    std::array<int, 81> solution{};
    std::array<int, 81> value{};
    std::array<uint16_t, 81> notes{};
    std::array<uint8_t, 81> given{};
    std::array<uint8_t, 81> hinted{};

    std::vector<Snapshot> undo;
    int selected = 0;
    int difficulty = 1;
    int gameNo = 0;
    int mistakes = 0;
    int hints = 0;
    bool notesMode = false;
    bool won = false;

    void Reset(const GeneratedPuzzle& generated, int level) {
        puzzle = generated.puzzle;
        solution = generated.solution;

        for (int i = 0; i < 81; ++i) {
            given[i] = static_cast<uint8_t>(puzzle[i] != 0 ? 1 : 0);
        }

        ++gameNo;
        difficulty = level;

        std::array<int, 81> empty{};
        int emptyCount = 0;
        for (int i = 0; i < 81; ++i) {
            if (puzzle[i] == 0) {
                empty[emptyCount++] = i;
            }
        }
        selected = emptyCount > 0 ? empty[RandomInt(0, emptyCount - 1)] : 40;

        Restart();
    }

    void Restart() {
        value = puzzle;
        notes.fill(0);
        hinted.fill(0);
        undo.clear();

        mistakes = 0;
        hints = 0;
        notesMode = false;
        won = false;

        if (selected < 0 || selected >= 81 || given[selected] != 0) {
            std::array<int, 81> empty{};
            int emptyCount = 0;
            for (int i = 0; i < 81; ++i) {
                if (puzzle[i] == 0) {
                    empty[emptyCount++] = i;
                }
            }
            selected = emptyCount > 0 ? empty[RandomInt(0, emptyCount - 1)] : 40;
        }
    }

    int CorrectCount() const {
        int count = 0;
        for (int i = 0; i < 81; ++i) {
            if (value[i] != 0 && value[i] == solution[i]) {
                ++count;
            }
        }
        return count;
    }

    int Remaining(int number) const {
        int fixed = 0;
        for (int i = 0; i < 81; ++i) {
            if (value[i] == number && value[i] == solution[i]) {
                ++fixed;
            }
        }
        return 9 - fixed;
    }

    bool IsBad(int idx) const {
        return !given[idx] && value[idx] != 0 && value[idx] != solution[idx];
    }

    bool IsGiven(int idx) const { return given[idx] != 0; }

    void PushUndo() {
        if (undo.size() >= 240) {
            undo.erase(undo.begin());
        }
        Snapshot snap;
        snap.value = value;
        snap.notes = notes;
        snap.hinted = hinted;
        snap.mistakes = mistakes;
        snap.hints = hints;
        undo.push_back(snap);
    }

    void RemovePeerNotes(int idx, int number) {
        const int r = idx / 9;
        const int c = idx % 9;
        const int br = (r / 3) * 3;
        const int bc = (c / 3) * 3;
        const uint16_t bit = static_cast<uint16_t>(1u << number);

        for (int i = 0; i < 9; ++i) {
            notes[r * 9 + i] &= static_cast<uint16_t>(~bit);
            notes[i * 9 + c] &= static_cast<uint16_t>(~bit);
        }
        for (int rr = br; rr < br + 3; ++rr) {
            for (int cc = bc; cc < bc + 3; ++cc) {
                notes[rr * 9 + cc] &= static_cast<uint16_t>(~bit);
            }
        }
    }

    bool CheckWin() {
        for (int i = 0; i < 81; ++i) {
            if (value[i] != solution[i]) {
                return false;
            }
        }
        won = true;
        return true;
    }

    bool Place(int number, std::wstring& message) {
        message.clear();
        if (won || selected < 0 || selected >= 81) {
            return false;
        }
        if (given[selected] != 0) {
            message = L"题目数字不能修改";
            return false;
        }

        if (notesMode) {
            if (value[selected] != 0) {
                message = L"先擦除这一格，再记笔记";
                return false;
            }
            PushUndo();
            notes[selected] ^= static_cast<uint16_t>(1u << number);
            return true;
        }

        if (value[selected] == number && hinted[selected] == 0) {
            return false;
        }

        PushUndo();
        value[selected] = number;
        notes[selected] = 0;
        hinted[selected] = 0;

        if (number != solution[selected]) {
            ++mistakes;
            message = L"这一格不对，再想想";
            return true;
        }

        RemovePeerNotes(selected, number);
        CheckWin();
        return true;
    }

    bool Erase(std::wstring& message) {
        message.clear();
        if (won || selected < 0 || selected >= 81) {
            return false;
        }
        if (given[selected] != 0) {
            message = L"题目数字不能擦除";
            return false;
        }
        if (value[selected] == 0 && notes[selected] == 0) {
            message = L"这一格已经是空的";
            return false;
        }

        PushUndo();
        value[selected] = 0;
        notes[selected] = 0;
        hinted[selected] = 0;
        return true;
    }

    bool Undo(std::wstring& message) {
        message.clear();
        if (won) {
            return false;
        }
        if (undo.empty()) {
            message = L"没有可以撤销的操作";
            return false;
        }

        const Snapshot snap = undo.back();
        undo.pop_back();
        value = snap.value;
        notes = snap.notes;
        hinted = snap.hinted;
        mistakes = snap.mistakes;
        hints = snap.hints;
        return true;
    }

    bool Hint(std::wstring& message, int& hintedIndex) {
        message.clear();
        hintedIndex = -1;
        if (won) {
            return false;
        }

        int idx = selected;
        const bool selectedNeedsHelp =
            idx >= 0 && idx < 81 && given[idx] == 0 && value[idx] != solution[idx];

        if (!selectedNeedsHelp) {
            std::array<int, 81> candidates{};
            int count = 0;
            for (int i = 0; i < 81; ++i) {
                if (given[i] == 0 && value[i] != solution[i]) {
                    candidates[count++] = i;
                }
            }
            if (count == 0) {
                message = L"盘面已经完成";
                return false;
            }
            idx = candidates[RandomInt(0, count - 1)];
        }

        PushUndo();
        value[idx] = solution[idx];
        notes[idx] = 0;
        hinted[idx] = 1;
        ++hints;
        RemovePeerNotes(idx, solution[idx]);
        hintedIndex = idx;
        CheckWin();
        message = L"已填入一个正确答案";
        return true;
    }
};

// ---------------------------------------------------------------------------
//  主程序
// ---------------------------------------------------------------------------

enum class Overlay { None, Pause, NewGame, Help, Win };

class SudokuApp {
public:
    void Run();
    void ReleaseResources();

private:
    // ---- 绘制 ----
    void DrawFrame();
    void DrawBackground();
    void DrawTopBar();
    void DrawLogo();
    void DrawBoard();
    void DrawGrid();
    void DrawNumbers();
    void DrawNotes();
    void DrawPanel();
    void DrawStatCard(const Rect& r, const std::wstring& label,
                      const std::wstring& value, const std::wstring& suffix,
                      bool alert, bool clockIcon);
    void DrawNumberPad();
    void DrawUtilities();
    void DrawFooter();
    void DrawToast();
    void DrawBackdrop(int alpha);
    void DrawDialogCard(const Rect& r);
    void DrawNewGameDialog();
    void DrawHelpDialog();
    void DrawWinDialog();
    void DrawPauseDialog();
    void DrawGeneratingDialog();
    void DrawLevelCard(const Rect& r, int level, bool hover);

    // ---- 交互 ----
    void HandleKey(const key_msg& key);
    void HandleMouseDown();
    void HandleOverlayClick();
    void HandleGameClick();
    bool BoardCellAt(int mx, int my, int& row, int& col) const;
    Rect NumberButtonRect(int index) const;
    Rect UtilityButtonRect(int index) const;

    // ---- 状态 ----
    void RequestNewGame(int level);
    void RestartCurrentGame();
    void CompleteGeneration();
    void OpenOverlay(Overlay overlay);
    void CloseOverlay();
    void OnWin();
    void AfterAction(const std::wstring& message);
    void SetToast(const std::wstring& message);
    void MoveSelection(int dr, int dc);

    SudokuGame game_;
    GameTimer timer_;
    Overlay overlay_ = Overlay::None;

    bool generating_ = true;
    int pendingDifficulty_ = 1;
    bool winRecorded_ = false;
    long long winMs_ = 0;
    int winMistakes_ = 0;
    int winHints_ = 0;
    bool winNewBest_ = false;
    std::array<long long, 4> bestMs_{};

    int mouseX_ = 0;
    int mouseY_ = 0;
    int hoverCell_ = -1;

    int hintFlashIdx_ = -1;
    Clock::time_point hintFlashAt_{};

    std::wstring toast_;
    Clock::time_point toastAt_{};

    PIMAGE backdropImage_ = nullptr;
};

// ------------------------------ 主循环 ------------------------------------

void SudokuApp::Run() {
    while (is_run()) {
        while (kbmsg()) {
            const key_msg key = getkey();
            if (key.msg == key_msg_down) {
                HandleKey(key);
            }
        }

        while (mousemsg()) {
            const mouse_msg mouse = getmouse();
            mouseX_ = mouse.x;
            mouseY_ = mouse.y;
            if (mouse.is_down() && mouse.is_left()) {
                HandleMouseDown();
            }
        }

        hoverCell_ = -1;
        if (overlay_ == Overlay::None && !generating_) {
            int r = 0;
            int c = 0;
            if (BoardCellAt(mouseX_, mouseY_, r, c)) {
                hoverCell_ = r * 9 + c;
            }
        }

        if (generating_) {
            DrawFrame();
            flushwindow();
            CompleteGeneration();
            continue;
        }

        DrawFrame();
        flushwindow();
#ifdef _WIN32
        Sleep(15);
#else
        delay_ms(15);
#endif
    }
}

// ------------------------------ 状态管理 ----------------------------------

void SudokuApp::SetToast(const std::wstring& message) {
    toast_ = message;
    toastAt_ = Clock::now();
}

void SudokuApp::OpenOverlay(Overlay overlay) {
    timer_.Stop();
    overlay_ = overlay;
    toast_.clear();
}

void SudokuApp::CloseOverlay() {
    overlay_ = Overlay::None;
    if (!game_.won && !generating_) {
        timer_.Start();
    }
}

void SudokuApp::RequestNewGame(int level) {
    timer_.Stop();
    pendingDifficulty_ = level;
    generating_ = true;
    overlay_ = Overlay::None;
    toast_.clear();
}

void SudokuApp::RestartCurrentGame() {
    timer_.Stop();
    game_.Restart();
    winRecorded_ = false;
    hintFlashIdx_ = -1;
    overlay_ = Overlay::None;
    timer_.Reset();
    timer_.Start();
    SetToast(L"已重新开始本局");
}

void SudokuApp::CompleteGeneration() {
    const GeneratedPuzzle generated = GeneratePuzzle(pendingDifficulty_);
    game_.Reset(generated, pendingDifficulty_);
    winRecorded_ = false;
    hintFlashIdx_ = -1;
    overlay_ = Overlay::None;
    timer_.Reset();
    timer_.Start();
    generating_ = false;

    SetToast(std::wstring(kLevels[pendingDifficulty_].name) + L" · 第 " +
             std::to_wstring(game_.gameNo) + L" 局");
}

void SudokuApp::OnWin() {
    timer_.Stop();
    winRecorded_ = true;
    winMs_ = timer_.ElapsedMs();
    winMistakes_ = game_.mistakes;
    winHints_ = game_.hints;

    long long& best = bestMs_[game_.difficulty];
    winNewBest_ = (best == 0 || winMs_ < best);
    if (winNewBest_) {
        best = winMs_;
    }
    overlay_ = Overlay::Win;
    toast_.clear();
}

void SudokuApp::AfterAction(const std::wstring& message) {
    if (!message.empty()) {
        SetToast(message);
    }
    if (game_.won && !winRecorded_) {
        OnWin();
    }
}

void SudokuApp::MoveSelection(int dr, int dc) {
    int r = game_.selected / 9;
    int c = game_.selected % 9;
    r = std::max(0, std::min(8, r + dr));
    c = std::max(0, std::min(8, c + dc));
    game_.selected = r * 9 + c;
}

// ------------------------------ 输入处理 ----------------------------------

void SudokuApp::HandleKey(const key_msg& key) {
    if (generating_) {
        return;
    }

    if (overlay_ != Overlay::None) {
        if (overlay_ == Overlay::NewGame) {
            if (key.key >= key_1 && key.key <= key_4) {
                RequestNewGame(key.key - key_1);
                return;
            }
            if (key.key == key_esc) {
                CloseOverlay();
            }
            return;
        }

        if (overlay_ == Overlay::Help) {
            if (key.key == key_esc || key.key == key_enter || key.key == key_f1) {
                CloseOverlay();
            }
            return;
        }

        if (overlay_ == Overlay::Pause) {
            if (key.key == key_esc || key.key == key_enter || key.key == key_P) {
                CloseOverlay();
            } else if (key.key == key_R) {
                RestartCurrentGame();
            }
            return;
        }

        if (overlay_ == Overlay::Win) {
            if (key.key == key_esc) {
                overlay_ = Overlay::None;
            } else if (key.key == key_enter) {
                RequestNewGame(game_.difficulty);
            }
            return;
        }
    }

    if (key.key == key_esc || key.key == key_P) {
        OpenOverlay(Overlay::Pause);
        return;
    }
    if (key.key == key_f1) {
        OpenOverlay(Overlay::Help);
        return;
    }

    if (key.key == key_left || key.key == key_A) {
        MoveSelection(0, -1);
        return;
    }
    if (key.key == key_right || key.key == key_D) {
        MoveSelection(0, 1);
        return;
    }
    if (key.key == key_up || key.key == key_W) {
        MoveSelection(-1, 0);
        return;
    }
    if (key.key == key_down || key.key == key_S) {
        MoveSelection(1, 0);
        return;
    }

    if (key.key == key_N || key.key == key_space) {
        if (!game_.won) {
            game_.notesMode = !game_.notesMode;
            SetToast(game_.notesMode ? L"笔记模式已开启" : L"笔记模式已关闭");
        }
        return;
    }

    if (key.key == key_H) {
        if (!game_.won) {
            std::wstring message;
            int idx = -1;
            if (game_.Hint(message, idx)) {
                hintFlashIdx_ = idx;
                hintFlashAt_ = Clock::now();
            }
            AfterAction(message);
        }
        return;
    }

    if (key.key == key_E || key.key == key_delete || key.key == key_back ||
        key.key == key_0 || key.key == key_num0) {
        if (!game_.won) {
            std::wstring message;
            game_.Erase(message);
            AfterAction(message);
        }
        return;
    }

    if (key.key == key_U ||
        ((key.flags & key_flag_ctrl) != 0 && key.key == key_Z)) {
        if (!game_.won) {
            std::wstring message;
            game_.Undo(message);
            AfterAction(message);
        }
        return;
    }

    if (!game_.won) {
        int number = 0;
        if (key.key >= key_1 && key.key <= key_9) {
            number = key.key - key_1 + 1;
        } else if (key.key >= key_num1 && key.key <= key_num9) {
            number = key.key - key_num1 + 1;
        }
        if (number != 0) {
            std::wstring message;
            game_.Place(number, message);
            AfterAction(message);
        }
    }
}

bool SudokuApp::BoardCellAt(int mx, int my, int& row, int& col) const {
    if (mx < kBoardX || mx >= kBoardX + kBoardSize ||
        my < kBoardY || my >= kBoardY + kBoardSize) {
        return false;
    }
    col = (mx - kBoardX) / kCell;
    row = (my - kBoardY) / kCell;
    return row >= 0 && row < 9 && col >= 0 && col < 9;
}

Rect SudokuApp::NumberButtonRect(int index) const {
    const int gap = 16;
    const int bw = 176;
    const int bh = 84;
    const int row = index / 3;
    const int col = index % 3;
    return Rect{kInnerX + col * (bw + gap), 378 + row * (bh + 10), bw, bh};
}

Rect SudokuApp::UtilityButtonRect(int index) const {
    const int gap = 8;
    const int bw = 134;
    return Rect{kInnerX + index * (bw + gap), 670, bw, 62};
}

void SudokuApp::HandleMouseDown() {
    if (generating_) {
        return;
    }
    if (overlay_ != Overlay::None) {
        HandleOverlayClick();
        return;
    }
    HandleGameClick();
}

void SudokuApp::HandleGameClick() {
    const Rect pauseButton{1080, 28, 56, 50};
    const Rect helpButton{1148, 28, 108, 50};
    const Rect newGameButton{1268, 28, 176, 50};

    if (Hovered(pauseButton, mouseX_, mouseY_) && !game_.won) {
        OpenOverlay(Overlay::Pause);
        return;
    }
    if (Hovered(helpButton, mouseX_, mouseY_)) {
        OpenOverlay(Overlay::Help);
        return;
    }
    if (Hovered(newGameButton, mouseX_, mouseY_)) {
        OpenOverlay(Overlay::NewGame);
        return;
    }

    int r = 0;
    int c = 0;
    if (BoardCellAt(mouseX_, mouseY_, r, c)) {
        game_.selected = r * 9 + c;
        return;
    }

    if (game_.won) {
        return;
    }

    for (int i = 0; i < 9; ++i) {
        if (Hovered(NumberButtonRect(i), mouseX_, mouseY_)) {
            if (game_.Remaining(i + 1) <= 0) {
                return;
            }
            std::wstring message;
            game_.Place(i + 1, message);
            AfterAction(message);
            return;
        }
    }

    const Rect undoButton = UtilityButtonRect(0);
    const Rect eraseButton = UtilityButtonRect(1);
    const Rect notesButton = UtilityButtonRect(2);
    const Rect hintButton = UtilityButtonRect(3);

    if (Hovered(undoButton, mouseX_, mouseY_)) {
        std::wstring message;
        game_.Undo(message);
        AfterAction(message);
        return;
    }
    if (Hovered(eraseButton, mouseX_, mouseY_)) {
        std::wstring message;
        game_.Erase(message);
        AfterAction(message);
        return;
    }
    if (Hovered(notesButton, mouseX_, mouseY_)) {
        game_.notesMode = !game_.notesMode;
        SetToast(game_.notesMode ? L"笔记模式已开启" : L"笔记模式已关闭");
        return;
    }
    if (Hovered(hintButton, mouseX_, mouseY_)) {
        std::wstring message;
        int idx = -1;
        if (game_.Hint(message, idx)) {
            hintFlashIdx_ = idx;
            hintFlashAt_ = Clock::now();
        }
        AfterAction(message);
        return;
    }

    const Rect newGameWide{kInnerX, 748, kInnerW, 56};
    if (Hovered(newGameWide, mouseX_, mouseY_)) {
        OpenOverlay(Overlay::NewGame);
    }
}

void SudokuApp::HandleOverlayClick() {
    if (overlay_ == Overlay::NewGame) {
        for (int i = 0; i < 4; ++i) {
            const int col = i % 2;
            const int row = i / 2;
            const Rect card{390 + col * 380, 285 + row * 175, 360, 160};
            if (Hovered(card, mouseX_, mouseY_)) {
                RequestNewGame(i);
                return;
            }
        }
        const Rect cancel{640, 650, 220, 54};
        if (Hovered(cancel, mouseX_, mouseY_)) {
            CloseOverlay();
        }
        return;
    }

    if (overlay_ == Overlay::Help) {
        const Rect close{650, 690, 200, 54};
        if (Hovered(close, mouseX_, mouseY_)) {
            CloseOverlay();
        }
        return;
    }

    if (overlay_ == Overlay::Pause) {
        const Rect resume{560, 520, 180, 56};
        const Rect restart{760, 520, 180, 56};
        if (Hovered(resume, mouseX_, mouseY_)) {
            CloseOverlay();
        } else if (Hovered(restart, mouseX_, mouseY_)) {
            RestartCurrentGame();
        }
        return;
    }

    if (overlay_ == Overlay::Win) {
        const Rect replay{540, 575, 200, 56};
        const Rect choose{760, 575, 200, 56};
        const Rect view{700, 650, 100, 36};

        if (Hovered(replay, mouseX_, mouseY_)) {
            RequestNewGame(game_.difficulty);
        } else if (Hovered(choose, mouseX_, mouseY_)) {
            OpenOverlay(Overlay::NewGame);
        } else if (Hovered(view, mouseX_, mouseY_)) {
            overlay_ = Overlay::None;
        }
    }
}

// ------------------------------ 绘制：总览 --------------------------------

void SudokuApp::DrawFrame() {
    setbkcolor(kBg);
    cleardevice();

    DrawBackground();
    DrawTopBar();
    DrawBoard();
    DrawPanel();

    if (overlay_ == Overlay::None && !generating_) {
        DrawToast();
    }

    if (generating_) {
        DrawGeneratingDialog();
    } else if (overlay_ == Overlay::NewGame) {
        DrawNewGameDialog();
    } else if (overlay_ == Overlay::Help) {
        DrawHelpDialog();
    } else if (overlay_ == Overlay::Win) {
        DrawWinDialog();
    } else if (overlay_ == Overlay::Pause) {
        DrawPauseDialog();
    }
}

void SudokuApp::DrawBackground() {
    setfillcolor(Col(237, 242, 255));
    ege_fillcircle(1480.0f, 48.0f, 220.0f);

    setfillcolor(Col(250, 251, 254));
    ege_fillcircle(12.0f, 918.0f, 190.0f);

    setfillcolor(Col(241, 245, 252));
    ege_fillcircle(1460.0f, 900.0f, 150.0f);
}

// ------------------------------ 绘制：顶栏 --------------------------------

void SudokuApp::DrawLogo() {
    FillRound(Rect{56, 28, 56, 56}, 17.0f, Col(214, 220, 245));
    FillRound(Rect{56, 24, 56, 56}, 17.0f, kAccent);

    const int gx = 68;
    const int gy = 36;
    const int step = 14;

    setfillcolor(Col(255, 255, 255));
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            ege_fillrect(static_cast<float>(gx + c * step),
                         static_cast<float>(gy + r * step), 7.0f, 7.0f);
        }
    }
}

void SudokuApp::DrawTopBar() {
    DrawLogo();

    DrawText(128, 15, L"数独", 40, kInk, 700);
    DrawText(130, 69, L"SUDOKU  ·  静心推理", 18, kMutedLight, 500);

    const Rect pauseButton{1080, 28, 56, 50};
    const Rect helpButton{1148, 28, 108, 50};
    const Rect newGameButton{1268, 28, 176, 50};

    const bool canHover = overlay_ == Overlay::None && !generating_;

    // 暂停（图标按钮）
    {
        const bool hov = canHover && !game_.won && Hovered(pauseButton, mouseX_, mouseY_);
        FillRound(pauseButton, 14.0f, hov ? kAccentSoft : kSurface);
        StrokeRound(pauseButton, 14.0f, hov ? kAccentBorder : kLine, 1.0f);
        DrawPauseBars(1108, 53, game_.won ? Col(190, 197, 209) : (hov ? kAccent : kMuted), 24);
    }

    DrawButton(helpButton, L"帮助", ButtonStyle::Light,
               canHover && Hovered(helpButton, mouseX_, mouseY_), false, 20);
    DrawButton(newGameButton, L"+   新游戏", ButtonStyle::Primary,
               canHover && Hovered(newGameButton, mouseX_, mouseY_), false, 20);

    HLine(56, 1444, 106, kLineSoft, 1.0f);
}

// ------------------------------ 绘制：棋盘 --------------------------------

void SudokuApp::DrawBoard() {
    DrawCard(Rect{kCardX, kCardY, kCardSize, kCardSize}, 20.0f, true);

    FillRect(Rect{kBoardX, kBoardY, kBoardSize, kBoardSize}, kSurface);

    const int selected = game_.selected;
    const int selectedValue = (selected >= 0 && selected < 81) ? game_.value[selected] : 0;
    const int sr = selected / 9;
    const int sc = selected % 9;

    for (int idx = 0; idx < 81; ++idx) {
        const int r = idx / 9;
        const int c = idx % 9;
        const int x = kBoardX + c * kCell;
        const int y = kBoardY + r * kCell;
        const Rect cell{x, y, kCell, kCell};

        const bool isSelected = (idx == selected);
        const bool isPeer = (r == sr || c == sc ||
                             (r / 3 == sr / 3 && c / 3 == sc / 3));
        const bool sameValue = (selectedValue != 0 && game_.value[idx] == selectedValue);
        const bool bad = game_.IsBad(idx);

        color_t fill = kSurface;
        if (isSelected) {
            fill = bad ? Col(255, 231, 231) : kCellSelect;
        } else if (bad) {
            fill = kErrorBg;
        } else if (sameValue) {
            fill = kCellSame;
        } else if (isPeer) {
            fill = kCellPeer;
        } else if (idx == hoverCell_) {
            fill = Col(247, 249, 255);
        }

        FillRect(cell, fill);
    }

    DrawGrid();
    DrawNumbers();
    DrawNotes();

    // 当前选中框
    if (selected >= 0 && selected < 81 && overlay_ == Overlay::None && !generating_) {
        const int x = kBoardX + sc * kCell;
        const int y = kBoardY + sr * kCell;
        setlinewidth(3.0f);
        setcolor(kAccent);
        ege_rectangle(static_cast<float>(x + 2.0f), static_cast<float>(y + 2.0f),
                      static_cast<float>(kCell - 4), static_cast<float>(kCell - 4));
    }

    // 悬停框
    if (hoverCell_ >= 0 && hoverCell_ != selected &&
        overlay_ == Overlay::None && !generating_) {
        const int hc = hoverCell_ % 9;
        const int hr = hoverCell_ / 9;
        const int x = kBoardX + hc * kCell;
        const int y = kBoardY + hr * kCell;
        setlinewidth(1.6f);
        setcolor(kAccentBorder);
        ege_rectangle(static_cast<float>(x + 1.5f), static_cast<float>(y + 1.5f),
                      static_cast<float>(kCell - 3), static_cast<float>(kCell - 3));
    }

    // 提示闪烁框
    if (hintFlashIdx_ >= 0 && overlay_ == Overlay::None) {
        const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                      Clock::now() - hintFlashAt_)
                                      .count();
        if (elapsed >= 0 && elapsed < 2200) {
            const int alpha = static_cast<int>(210 * (1.0 - elapsed / 2200.0));
            const int hc = hintFlashIdx_ % 9;
            const int hr = hintFlashIdx_ / 9;
            const int x = kBoardX + hc * kCell;
            const int y = kBoardY + hr * kCell;

            ege_setalpha(static_cast<unsigned char>(alpha));
            setlinewidth(4.0f);
            setcolor(kHint);
            ege_rectangle(static_cast<float>(x + 3.0f), static_cast<float>(y + 3.0f),
                          static_cast<float>(kCell - 6), static_cast<float>(kCell - 6));
            ege_setalpha(255);
        }
    }
}

void SudokuApp::DrawGrid() {
    // 细线
    setlinewidth(1.2f);
    setcolor(Col(229, 233, 241));
    for (int i = 1; i <= 8; ++i) {
        if (i % 3 == 0) {
            continue;
        }
        const int x = kBoardX + i * kCell;
        const int y = kBoardY + i * kCell;
        ege_line(static_cast<float>(x), static_cast<float>(kBoardY),
                 static_cast<float>(x), static_cast<float>(kBoardY + kBoardSize));
        ege_line(static_cast<float>(kBoardX), static_cast<float>(y),
                 static_cast<float>(kBoardX + kBoardSize), static_cast<float>(y));
    }

    // 宫线
    setlinewidth(2.4f);
    setcolor(Col(174, 184, 202));
    for (int i = 3; i <= 6; i += 3) {
        const int x = kBoardX + i * kCell;
        const int y = kBoardY + i * kCell;
        ege_line(static_cast<float>(x), static_cast<float>(kBoardY),
                 static_cast<float>(x), static_cast<float>(kBoardY + kBoardSize));
        ege_line(static_cast<float>(kBoardX), static_cast<float>(y),
                 static_cast<float>(kBoardX + kBoardSize), static_cast<float>(y));
    }

    // 外框
    setlinewidth(2.8f);
    setcolor(Col(157, 168, 190));
    ege_rectangle(static_cast<float>(kBoardX), static_cast<float>(kBoardY),
                  static_cast<float>(kBoardSize), static_cast<float>(kBoardSize));
}

void SudokuApp::DrawNumbers() {
    // 题目数字（较粗、深色）
    UseFont(46, 650, kNumFont);
    for (int idx = 0; idx < 81; ++idx) {
        if (game_.given[idx] == 0 || game_.value[idx] == 0) {
            continue;
        }
        wchar_t digit[2] = {static_cast<wchar_t>(L'0' + game_.value[idx]), L'\0'};
        const int x = kBoardX + (idx % 9) * kCell;
        const int y = kBoardY + (idx / 9) * kCell;
        settextcolor(kGiven);
        const int tw = textwidth(digit);
        const int th = textheight(digit);
        outtextxy(x + (kCell - tw) / 2, y + (kCell - th) / 2 + 1, digit);
    }

    // 玩家填写 / 提示数字
    UseFont(46, 600, kNumFont);
    for (int idx = 0; idx < 81; ++idx) {
        if (game_.given[idx] != 0 || game_.value[idx] == 0) {
            continue;
        }
        wchar_t digit[2] = {static_cast<wchar_t>(L'0' + game_.value[idx]), L'\0'};
        const int x = kBoardX + (idx % 9) * kCell;
        const int y = kBoardY + (idx / 9) * kCell;
        settextcolor(game_.IsBad(idx) ? kError
                                      : (game_.hinted[idx] ? kHint : kUser));
        const int tw = textwidth(digit);
        const int th = textheight(digit);
        outtextxy(x + (kCell - tw) / 2, y + (kCell - th) / 2 + 1, digit);
    }
}

void SudokuApp::DrawNotes() {
    UseFont(15, 500, kNumFont);
    for (int idx = 0; idx < 81; ++idx) {
        if (game_.value[idx] != 0 || game_.notes[idx] == 0) {
            continue;
        }

        const int x = kBoardX + (idx % 9) * kCell;
        const int y = kBoardY + (idx / 9) * kCell;
        const bool selected = (idx == game_.selected);
        const color_t noteColor = selected ? Col(83, 99, 143) : kNote;

        for (int n = 1; n <= 9; ++n) {
            if ((game_.notes[idx] & (1u << n)) == 0) {
                continue;
            }
            const int slot = n - 1;
            const int cx = x + 14 + (slot % 3) * 23;
            const int cy = y + 14 + (slot / 3) * 23;
            wchar_t digit[2] = {static_cast<wchar_t>(L'0' + n), L'\0'};
            settextcolor(noteColor);
            const int tw = textwidth(digit);
            const int th = textheight(digit);
            outtextxy(cx - tw / 2, cy - th / 2, digit);
        }
    }
}

// ------------------------------ 绘制：右侧面板 ----------------------------

void SudokuApp::DrawStatCard(const Rect& r, const std::wstring& label,
                             const std::wstring& value, const std::wstring& suffix,
                             bool alert, bool clockIcon) {
    FillRound(r, 12.0f, Col(248, 250, 254));
    StrokeRound(r, 12.0f, Col(234, 238, 246), 1.0f);

    if (clockIcon) {
        DrawClockIcon(r.x + 28, r.y + 28, kMuted);
    } else {
        DrawAlertIcon(r.x + 28, r.y + 28, alert ? kError : kMuted);
    }

    DrawText(r.x + 48, r.y + 12, label, 18, kMuted, 500);
    DrawText(r.x + 24, r.y + 40, value, 36, alert ? kError : kInk, 600,
             kNumFont);

    if (!suffix.empty()) {
        const int vw = TextW(value, 36, 600, kNumFont);
        DrawText(r.x + 24 + vw + 8, r.y + 58, suffix, 16, kMuted, 500);
    }
}

void SudokuApp::DrawNumberPad() {
    for (int i = 0; i < 9; ++i) {
        const int number = i + 1;
        const Rect r = NumberButtonRect(i);
        const int remaining = game_.Remaining(number);
        const bool disabled = game_.won || remaining <= 0;
        const bool active = !game_.won && game_.selected >= 0 &&
                            game_.value[game_.selected] == number;
        const bool hov = !disabled && Hovered(r, mouseX_, mouseY_);

        color_t fill = kSurface;
        color_t border = Col(229, 233, 241);
        color_t textColor = kInk;
        color_t countColor = kMuted;

        if (disabled) {
            fill = Col(247, 248, 251);
            border = Col(238, 241, 246);
            textColor = Col(190, 197, 209);
            countColor = Col(194, 201, 212);
        } else if (active) {
            fill = kAccentSoft;
            border = kAccentBorder;
            textColor = kAccent;
            countColor = kAccent;
        } else if (hov) {
            fill = Col(250, 251, 255);
            border = kAccentBorder;
        }

        FillRound(r, 12.0f, fill);
        StrokeRound(r, 12.0f, border, active ? 1.4f : 1.0f);

        const std::wstring digit(1, static_cast<wchar_t>(L'0' + number));
        DrawTextCenter(r.x + r.w / 2, r.y + 27, digit, 40, textColor, 600, kNumFont);
        DrawTextCenter(r.x + r.w / 2, r.y + 68,
                       remaining > 0 ? L"剩 " + std::to_wstring(remaining) : L"已满",
                       18, countColor, 500);
    }
}

void SudokuApp::DrawUtilities() {
    const bool canUse = !game_.won;
    const bool canUndo = canUse && !game_.undo.empty();

    DrawButton(UtilityButtonRect(0), L"撤销", ButtonStyle::Light,
               canUndo && Hovered(UtilityButtonRect(0), mouseX_, mouseY_),
               !canUndo, 20);
    DrawButton(UtilityButtonRect(1), L"擦除", ButtonStyle::Light,
               canUse && Hovered(UtilityButtonRect(1), mouseX_, mouseY_),
               !canUse, 20);
    DrawButton(UtilityButtonRect(2), L"笔记",
               game_.notesMode ? ButtonStyle::Selected : ButtonStyle::Light,
               canUse && Hovered(UtilityButtonRect(2), mouseX_, mouseY_),
               !canUse, 20);
    DrawButton(UtilityButtonRect(3), L"提示", ButtonStyle::Light,
               canUse && Hovered(UtilityButtonRect(3), mouseX_, mouseY_),
               !canUse, 20);
}

void SudokuApp::DrawFooter() {
    DrawTextCenter(kW / 2, 864,
                   L"方向键移动 · 1-9 填数 · 空格笔记 · H 提示 · E 擦除 · Ctrl+Z 撤销 · P 暂停 · F1 帮助",
                   20, kMuted, 500);
}

void SudokuApp::DrawPanel() {
    DrawCard(Rect{kPanelX, kPanelY, kPanelW, kPanelH}, 20.0f, true);

    DrawText(kInnerX, 128, L"对局", 30, kInk, 700);

    const std::wstring sub = L"第 " + std::to_wstring(game_.gameNo) +
                             L" 局 · 已完成 " +
                             std::to_wstring(game_.CorrectCount()) + L" / 81";
    DrawText(kInnerX, 170, sub, 18, kMuted, 500);

    // 难度标签
    const LevelInfo& level = kLevels[game_.difficulty];
    const Rect pill{1336, 128, 72, 34};
    FillRound(pill, 17.0f, level.soft);
    DrawTextCenter(pill.x + pill.w / 2, pill.y + 17, level.name, 18, level.color, 600);

    // 时间 / 错误
    const std::wstring timeText = FormatTime(timer_.ElapsedMs());
    DrawStatCard(Rect{kInnerX, 204, 272, 104}, L"用时", timeText, L"", false, true);

    const int mistakes = game_.mistakes;
    DrawStatCard(Rect{kInnerX + 288, 204, 272, 104}, L"错误",
                 std::to_wstring(mistakes), L"次", mistakes > 0, false);

    // 进度条
    const int progress = game_.CorrectCount();
    const Rect progressTrack{kInnerX, 326, kInnerW, 6};
    FillRound(progressTrack, 3.0f, Col(234, 238, 246));
    if (progress > 0) {
        const int pw = std::max(6, kInnerW * progress / 81);
        FillRound(Rect{kInnerX, 326, pw, 6}, 3.0f, kAccent);
    }

    DrawText(kInnerX, 344, L"数字", 20, kInkSoft, 600);
    DrawTextRight(kInnerX + kInnerW, 344,
                  game_.notesMode ? L"笔记模式 · 开" : L"选择数字填入", 18,
                  game_.notesMode ? kAccent : kMuted, 500);

    DrawNumberPad();
    DrawUtilities();

    const Rect newGameWide{kInnerX, 748, kInnerW, 56};
    DrawButton(newGameWide, L"+   新游戏", ButtonStyle::Primary,
               Hovered(newGameWide, mouseX_, mouseY_), false, 21);

    DrawFooter();
}

// ------------------------------ 绘制：浮层 --------------------------------

void SudokuApp::DrawBackdrop(int alpha) {
    // EGE 的 ege_setalpha 对普通填充并不总是生效，这里预先制作一张
    // 深色图像，再用 putimage_alphablend 做真正的半透明遮罩。
    if (backdropImage_ == nullptr) {
        backdropImage_ = newimage(kW, kH);
        PIMAGE previous = gettarget();
        settarget(backdropImage_);
        setfillcolor(Col(15, 23, 42));
        ege_fillrect(0.0f, 0.0f, static_cast<float>(kW), static_cast<float>(kH));
        settarget(previous);
    }

    putimage_alphablend(nullptr, backdropImage_, 0, 0,
                        static_cast<unsigned char>(alpha), COLORTYPE_RGB32);
}

void SudokuApp::ReleaseResources() {
    if (backdropImage_ != nullptr) {
        delimage(backdropImage_);
        backdropImage_ = nullptr;
    }
}

void SudokuApp::DrawDialogCard(const Rect& r) {
    FillRound(Rect{r.x, r.y + 10, r.w, r.h}, 22.0f, Col(39, 49, 68));
    FillRound(r, 22.0f, kSurface);
    StrokeRound(r, 22.0f, Col(230, 234, 242), 1.0f);
}

void SudokuApp::DrawLevelCard(const Rect& r, int level, bool hover) {
    const LevelInfo& info = kLevels[level];

    FillRound(r, 18.0f, hover ? kSurface : Col(250, 251, 254));
    StrokeRound(r, 18.0f, hover ? info.color : Col(229, 233, 241),
                hover ? 2.0f : 1.2f);

    setfillcolor(info.color);
    ege_fillcircle(static_cast<float>(r.x + 30), static_cast<float>(r.y + 32), 5.5f);

    DrawText(r.x + 46, r.y + 15, info.name, 28, kInk, 700);
    DrawTextRight(r.x + r.w - 22, r.y + 21,
                  std::to_wstring(info.holes) + L" 个空格", 17, kMuted, 500);
    DrawText(r.x + 26, r.y + 58, info.desc, 18, kMuted, 500);

    const Rect badge{r.x + 26, r.y + 105, 120, 28};
    FillRound(badge, 14.0f, info.soft);
    DrawTextCenter(badge.x + badge.w / 2, badge.y + 14, L"保证唯一解", 15,
                   info.color, 600);

    // 右下角的难度刻度
    for (int bar = 0; bar < 4; ++bar) {
        const int bh = 9 + bar * 6;
        const int bx = r.x + r.w - 80 + bar * 14;
        const int by = r.y + 132 - bh;
        FillRound(Rect{bx, by, 7, bh}, 3.0f,
                  bar <= level ? info.color : Col(229, 233, 242));
    }

    if (hover) {
        DrawTextRight(r.x + r.w - 22, r.y + 58, L"开始  →", 16, info.color, 600);
    }
}

void SudokuApp::DrawNewGameDialog() {
    DrawBackdrop(135);
    const Rect dialog{330, 140, 840, 660};
    DrawDialogCard(dialog);

    DrawText(390, 170, L"开始新对局", 40, kInk, 700);
    DrawText(390, 228, L"每道题都会随机生成，并且只有一个解", 20, kMuted, 500);

    for (int i = 0; i < 4; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const Rect card{390 + col * 380, 285 + row * 175, 360, 160};
        DrawLevelCard(card, i, Hovered(card, mouseX_, mouseY_));
    }

    const Rect cancel{640, 650, 220, 54};
    DrawButton(cancel, game_.won ? L"关闭" : L"继续当前对局", ButtonStyle::Light,
               Hovered(cancel, mouseX_, mouseY_), false, 20);

    DrawTextCenter(kW / 2, 728, L"按 1-4 快速选择，Esc 返回", 18, kMuted, 400);
}

void SudokuApp::DrawHelpDialog() {
    DrawBackdrop(135);
    const Rect dialog{300, 120, 900, 690};
    DrawDialogCard(dialog);

    DrawText(360, 155, L"玩法与操作", 40, kInk, 700);
    DrawText(360, 215, L"用逻辑填满整个盘面，享受安静的推理时刻。", 20,
             kMuted, 500);

    DrawText(360, 265, L"规则", 22, kAccent, 700);

    const wchar_t* rules[3] = {
        L"每一行、每一列、每个 3×3 宫内，1-9 都只能出现一次。",
        L"点击格子选中，再点右侧数字或按键盘 1-9 填入。",
        L"开启“笔记”可记录候选数；“提示”会填入一个正确答案。",
    };
    for (int i = 0; i < 3; ++i) {
        setfillcolor(kAccentBorder);
        ege_fillcircle(368.0f, static_cast<float>(313 + i * 45), 3.2f);
        DrawText(382, 302 + i * 45, rules[i], 20, kInkSoft, 400);
    }

    DrawText(360, 465, L"快捷键", 22, kAccent, 700);

    struct Shortcut {
        const wchar_t* key;
        const wchar_t* desc;
    };
    const Shortcut leftKeys[3] = {
        {L"方向键 / WASD", L"移动选择"},
        {L"1-9", L"填入数字"},
        {L"0 / Delete", L"擦除"},
    };
    const Shortcut rightKeys[4] = {
        {L"N / 空格", L"笔记模式"},
        {L"H", L"提示"},
        {L"Ctrl+Z / U", L"撤销"},
        {L"P / F1", L"暂停 / 帮助"},
    };

    auto drawShortcut = [&](int x, int y, const Shortcut& sc) {
        const int keyW = TextW(sc.key, 17, 500) + 24;
        const Rect keyChip{x, y, keyW, 32};
        FillRound(keyChip, 9.0f, Col(243, 245, 250));
        StrokeRound(keyChip, 9.0f, Col(228, 232, 241), 1.0f);
        DrawTextCenter(x + keyW / 2, y + 16, sc.key, 17, kInkSoft, 500);
        DrawText(x + keyW + 10, y + 6, sc.desc, 18, kMuted, 400);
    };

    for (int i = 0; i < 3; ++i) {
        drawShortcut(360, 505 + i * 40, leftKeys[i]);
    }
    for (int i = 0; i < 4; ++i) {
        drawShortcut(760, 505 + i * 40, rightKeys[i]);
    }

    const Rect close{650, 690, 200, 54};
    DrawButton(close, L"知道了", ButtonStyle::Primary,
               Hovered(close, mouseX_, mouseY_), false, 20);

    DrawTextCenter(kW / 2, 772, L"按 Esc 返回游戏", 17, kMuted, 400);
}

void SudokuApp::DrawWinDialog() {
    DrawBackdrop(140);
    const Rect dialog{430, 205, 640, 520};
    DrawDialogCard(dialog);

    // 对勾徽章
    setfillcolor(kAccentSoft);
    ege_fillcircle(750.0f, 265.0f, 34.0f);
    setlinewidth(4.5f);
    setcolor(kAccent);
    ege_line(735.0f, 265.0f, 745.0f, 276.0f);
    ege_line(745.0f, 276.0f, 767.0f, 253.0f);

    DrawTextCenter(kW / 2, 335, L"完成！", 40, kInk, 700);

    std::wstring quote;
    if (winMistakes_ == 0) {
        quote = L"全程零失误，逻辑与耐心都满分。";
    } else if (winMistakes_ <= 2) {
        quote = L"非常出色，只差一点点就完美了。";
    } else {
        quote = L"顺利完成，下一次会更快。";
    }
    DrawTextCenter(kW / 2, 390, quote, 20, kMuted, 400);

    const int boxW = 180;
    const int gap = 20;
    const int startX = 460;
    const std::wstring values[3] = {
        FormatTime(winMs_),
        std::to_wstring(winMistakes_) + L" 次",
        std::to_wstring(winHints_) + L" 次",
    };
    const wchar_t* labels[3] = {L"用时", L"错误", L"提示"};
    for (int i = 0; i < 3; ++i) {
        const Rect box{startX + i * (boxW + gap), 425, boxW, 100};
        FillRound(box, 14.0f, Col(248, 250, 254));
        DrawTextCenter(box.x + box.w / 2, box.y + 28, labels[i], 18, kMuted, 500);
        DrawTextCenter(box.x + box.w / 2, box.y + 64, values[i], 26, kInk, 600);
    }

    const std::wstring bestLine =
        winNewBest_ ? L"新纪录 · 本次最佳 " + FormatTime(winMs_)
                    : L"本次最佳 " + FormatTime(bestMs_[game_.difficulty]);
    DrawTextCenter(kW / 2, 550, bestLine, 18,
                   winNewBest_ ? kAccent : kMuted, 500);

    const Rect replay{540, 575, 200, 56};
    const Rect choose{760, 575, 200, 56};
    DrawButton(replay, L"再来一局", ButtonStyle::Primary,
               Hovered(replay, mouseX_, mouseY_), false, 20);
    DrawButton(choose, L"选择难度", ButtonStyle::Light,
               Hovered(choose, mouseX_, mouseY_), false, 20);

    const Rect view{700, 650, 100, 36};
    DrawButton(view, L"查看棋盘", ButtonStyle::Ghost,
               Hovered(view, mouseX_, mouseY_), false, 17);
}

void SudokuApp::DrawPauseDialog() {
    DrawBackdrop(135);
    const Rect dialog{490, 245, 520, 410};
    DrawDialogCard(dialog);

    setfillcolor(kAccentSoft);
    ege_fillcircle(750.0f, 310.0f, 34.0f);
    DrawPauseBars(750, 310, kAccent, 28);

    DrawTextCenter(kW / 2, 380, L"已暂停", 36, kInk, 700);
    DrawTextCenter(kW / 2, 430, L"计时已停止，休息一下", 18, kMuted, 400);
    DrawTextCenter(kW / 2, 475, FormatTime(timer_.ElapsedMs()), 30, kInkSoft, 600,
                   kNumFont);

    const Rect resume{560, 520, 180, 56};
    const Rect restart{760, 520, 180, 56};
    DrawButton(resume, L"继续游戏", ButtonStyle::Primary,
               Hovered(resume, mouseX_, mouseY_), false, 20);
    DrawButton(restart, L"重新开始", ButtonStyle::Light,
               Hovered(restart, mouseX_, mouseY_), false, 20);

    DrawTextCenter(kW / 2, 605, L"按 Esc 或 P 继续", 18, kMuted, 400);
}

void SudokuApp::DrawGeneratingDialog() {
    DrawBackdrop(105);
    const Rect dialog{490, 350, 520, 230};
    DrawDialogCard(dialog);

    const float cx = 750.0f;
    const float cy = 405.0f;
    setlinewidth(4.0f);
    setcolor(Col(228, 232, 243));
    ege_circle(cx, cy, 24.0f);

    const int angle = static_cast<int>((TickMillis() / 5) % 360);
    setlinewidth(4.5f);
    setcolor(kAccent);
    ege_arc(cx - 24.0f, cy - 24.0f, 48.0f, 48.0f,
            static_cast<float>(angle), 270.0f);

    DrawTextCenter(kW / 2, 450, L"正在生成题目", 24, kInk, 600);
    DrawTextCenter(kW / 2, 487, L"随机终盘 · 唯一解校验", 17, kMuted, 400);
}

void SudokuApp::DrawToast() {
    if (toast_.empty()) {
        return;
    }
    const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  Clock::now() - toastAt_)
                                  .count();
    if (elapsed < 0 || elapsed > 1900) {
        return;
    }

    const int tw = TextW(toast_, 19, 500);
    const int w = tw + 56;
    const int h = 40;
    const int x = (kW - w) / 2;
    const int y = 882;

    FillRound(Rect{x, y + 3, w, h}, 20.0f, Col(217, 222, 232));
    FillRound(Rect{x, y, w, h}, 20.0f, Col(40, 51, 70));
    DrawTextCenter(x + w / 2, y + h / 2, toast_, 19, Col(255, 255, 255), 500);
}

}  // namespace

// ---------------------------------------------------------------------------
//  入口
// ---------------------------------------------------------------------------

int main() {
#ifdef _WIN32
    SetProcessDPIAware();
#endif
    initgraph(kW, kH, INIT_RENDERMANUAL | INIT_NOFORCEEXIT);
    setcaption(L"数独 · Sudoku");
    setrendermode(RENDER_MANUAL);
    setbkmode(TRANSPARENT);
    setbkcolor(kBg);
    cleardevice();
    ege_enable_aa(true);

    // 将固定尺寸窗口放到屏幕中央
#ifdef _WIN32
    if (HWND hwnd = getHWnd()) {
        RECT wr{};
        GetWindowRect(hwnd, &wr);
        const int ww = wr.right - wr.left;
        const int wh = wr.bottom - wr.top;
        const int sw = GetSystemMetrics(SM_CXSCREEN);
        const int sh = GetSystemMetrics(SM_CYSCREEN);
        SetWindowPos(hwnd, nullptr, (sw - ww) / 2, (sh - wh) / 2, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER);
    }

#endif

    SudokuApp app;
    app.Run();
    app.ReleaseResources();

    closegraph();
    return 0;
}
