// Run against the real UI module with a small window-manager test double.
// No game assets, SDL window or saved game is modified by these tests.
#include "inventory_filter_ui.h"
#include "inventory_filter_art.h"
#include "svga.h"
#include "window_manager.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <map>
#include <vector>

namespace fallout {
unsigned char _cmap[768];
unsigned char _colorTable[32768];

struct TestWindow {
    Rect rect;
    int width;
    int height;
    int flags;
    std::vector<unsigned char> buffer;
};
struct TestButton {
    int window;
    int event;
    unsigned char* normal;
    unsigned char* pressed;
    unsigned char* hover;
};
std::map<int, TestWindow> windows;
std::map<int, TestButton> buttons;
std::vector<int> order;
int width = 1280, height = 800, nextWindow = 1, nextButton = 1;
int failButton = -1, failWindow = -1;

int screenGetWidth() { return width; }
int screenGetHeight() { return height; }
int windowCreate(int x, int y, int w, int h, int, int flags)
{
    if (nextWindow == failWindow) {
        nextWindow++;
        return -1;
    }
    assert(x >= 0 && y >= 0 && x + w <= width && y + h <= height);
    int id = nextWindow++;
    windows.emplace(id, TestWindow { { x, y, x + w - 1, y + h - 1 }, w, h, flags,
        std::vector<unsigned char>(w * h) });
    order.push_back(id);
    return id;
}
void windowDestroy(int win)
{
    assert(windows.erase(win) == 1);
    order.erase(std::remove(order.begin(), order.end(), win), order.end());
    for (auto it = buttons.begin(); it != buttons.end();) {
        if (it->second.window == win) it = buttons.erase(it);
        else ++it;
    }
}
int windowGetRect(int win, Rect* rect)
{
    auto it = windows.find(win);
    if (it == windows.end()) return -1;
    *rect = it->second.rect;
    return 0;
}
unsigned char* windowGetBuffer(int win) { return windows.at(win).buffer.data(); }
void windowShow(int win)
{
    assert(windows.count(win));
    order.erase(std::remove(order.begin(), order.end(), win), order.end());
    order.push_back(win);
}
int buttonCreate(int win, int x, int y, int w, int h, int enter, int leave, int down,
    int up, unsigned char* normal, unsigned char* pressed, unsigned char* hover, int)
{
    assert(windows.count(win));
    assert(x >= 0 && y >= 0 && x + w <= windows.at(win).width && y + h <= windows.at(win).height);
    assert(((w == 32 && h == 20) || (w == 48 && h == 30))
        && enter == -1 && leave == -1 && down == -1);
    if (nextButton == failButton) { nextButton++; return -1; }
    int id = nextButton++;
    buttons.emplace(id, TestButton { win, up, normal, pressed, hover });
    return id;
}
int _win_register_button_image(int id, unsigned char* normal, unsigned char* pressed, unsigned char* hover, bool)
{
    TestButton& button = buttons.at(id);
    button.normal = normal; button.pressed = pressed; button.hover = hover;
    return 0;
}

void reset(int w, int h)
{
    inventoryFilterUiClose();
    windows.clear(); buttons.clear(); order.clear();
    width = w; height = h; failButton = failWindow = -1;
    for (int i = 0; i < 768; i++) _cmap[i] = kInventoryFilterPalette[i] / 4;
}

void checkScene(int w, int h, InventoryFilterUiLayout layout, Rect rect,
    bool vertical, bool large, const Rect* dialogue = nullptr)
{
    reset(w, h);
    int owner = windowCreate(rect.left, rect.top, rect.right - rect.left + 1,
        rect.bottom - rect.top + 1, 0, WINDOW_MODAL);
    int anchorWindow = dialogue == nullptr ? -1 : windowCreate(dialogue->left, dialogue->top,
        dialogue->right - dialogue->left + 1, dialogue->bottom - dialogue->top + 1, 0, WINDOW_DONT_MOVE_TOP);
    Rect anchor = dialogue == nullptr ? rect : *dialogue;
    size_t baseWindows = windows.size();
    bool dual = layout != InventoryFilterUiLayout::Inventory;
    inventoryFilterUiOpen(owner, layout, anchorWindow);
    inventoryFilterUiUpdate(0, 0);
    assert(windows.size() == baseWindows + (dual ? 2u : 1u));
    assert(buttons.size() == (dual ? 16u : 8u));
    Rect header;
    bool joined = inventoryFilterUiGetHeaderRect(owner, 40, &header);
    if (layout == InventoryFilterUiLayout::Inventory && vertical && rect.top >= 40) {
        assert(joined);
        assert(header.left == rect.left - (large ? 75 : 50));
        assert(header.right == rect.right);
        assert(header.bottom + 1 == rect.top && header.top == rect.top - 40);
    } else {
        assert(!joined); // other screens and small-height fallback keep their layout
    }
    for (const auto& entry : windows) {
        if (entry.first == owner || entry.first == anchorWindow) continue;
        const TestWindow& panel = entry.second;
        assert(panel.width == (vertical ? (large ? 75 : 50) : 292));
        assert(panel.height == (vertical ? (large ? 321 : 214) : 32));
        assert(panel.rect.right < anchor.left || panel.rect.left > anchor.right
            || panel.rect.bottom < anchor.top || panel.rect.top > anchor.bottom);
        if (vertical) {
            assert(panel.rect.right == anchor.left - 1 || panel.rect.left == anchor.right + 1);
            if (layout == InventoryFilterUiLayout::Trade) assert(panel.rect.bottom == anchor.bottom);
            else assert(panel.rect.top == anchor.top);
        }
        assert(std::any_of(panel.buffer.begin(), panel.buffer.end(), [](int c) { return c != 0; }));
    }
    for (const auto& entry : buttons) {
        const TestButton& button = entry.second;
        bool target = false;
        int category = -1;
        assert(inventoryFilterUiTakeInput(button.event, &target, &category));
        assert(category >= 0 && category < 8);
        assert(target == (button.event >= 18008));
        assert(button.normal != button.pressed); // no active category on entry, including ALL
        for (int pixel = 0; pixel < (large ? 48 * 30 : 32 * 20); pixel++) {
            assert(button.normal[pixel] > 0 && button.normal[pixel] < 229);
        }
    }
    // L1 selections and mouse selections drive the same selected artwork.
    inventoryFilterUiUpdate(4, 6);
    for (const auto& entry : buttons) {
        const TestButton& button = entry.second;
        int category = (button.event - 18000) % 8;
        int selected = button.event >= 18008 ? 6 : 4;
        assert((button.normal == button.pressed) == (category == selected));
    }
    bool clickedSide;
    int clickedCategory;
    assert(inventoryFilterUiTakeInput(18004, &clickedSide, &clickedCategory));
    assert(!clickedSide && clickedCategory == 0); // repeat click clears the player's filter
    assert(inventoryFilterUiTakeInput(18002, &clickedSide, &clickedCategory));
    assert(!clickedSide && clickedCategory == 2); // a different category still selects it
    if (dual) {
        assert(inventoryFilterUiTakeInput(18014, &clickedSide, &clickedCategory));
        assert(clickedSide && clickedCategory == 0); // target side clears independently
    }
    inventoryFilterUiUpdate(0, 0); // L1 wraps to ALL: no pressed category
    for (const auto& entry : buttons) assert(entry.second.normal != entry.second.pressed);
    // Clicking a modal owner raises it; the next screen update restores
    // its sibling palettes above it without moving the owner itself.
    windowShow(owner);
    inventoryFilterUiUpdate(4, 6);
    assert(order.back() != owner);
    bool side;
    int category;
    assert(!inventoryFilterUiTakeInput(-1, &side, &category));
    assert(!inventoryFilterUiTakeInput(17999, &side, &category));
    assert(!inventoryFilterUiTakeInput(18016, &side, &category));
    if (!dual) assert(!inventoryFilterUiTakeInput(18008, &side, &category));
    inventoryFilterUiClose();
    assert(windows.size() == baseWindows && buttons.empty());
    assert(!inventoryFilterUiTakeInput(18000, &side, &category));
    assert(!inventoryFilterUiGetHeaderRect(owner, 40, &header));
    inventoryFilterUiClose(); // cleanup is idempotent
}
} // namespace fallout

int main()
{
    using namespace fallout;
    Rect deckDialogue = { 320, 450, 959, 639 };
    Rect pcDialogue = { 80, 350, 719, 539 };
    Rect narrowDialogue = { 50, 290, 689, 479 };
    checkScene(1280, 800, InventoryFilterUiLayout::Inventory, { 390, 211, 888, 587 }, true, true);
    checkScene(1280, 800, InventoryFilterUiLayout::Loot, { 371, 212, 907, 587 }, true, true);
    checkScene(1280, 800, InventoryFilterUiLayout::Trade, { 400, 450, 879, 629 }, true, true, &deckDialogue);
    checkScene(640, 480, InventoryFilterUiLayout::Inventory, { 80, 0, 578, 376 }, true, true);
    checkScene(640, 480, InventoryFilterUiLayout::Loot, { 80, 0, 616, 375 }, false, false);
    checkScene(800, 600, InventoryFilterUiLayout::Trade, { 160, 350, 639, 529 }, true, true, &pcDialogue);
    checkScene(740, 480, InventoryFilterUiLayout::Trade, { 130, 290, 609, 469 }, true, false, &narrowDialogue);
    checkScene(800, 600, InventoryFilterUiLayout::Loot, { 131, 112, 667, 487 }, true, true);
    reset(640, 480);
    int tinyOwner = windowCreate(80, 290, 480, 180, 0, WINDOW_MODAL);
    int tinyDialogue = windowCreate(0, 290, 640, 190, 0, WINDOW_DONT_MOVE_TOP);
    inventoryFilterUiOpen(tinyOwner, InventoryFilterUiLayout::Trade, tinyDialogue);
    assert(windows.size() == 2 && buttons.empty()); // do not cover portraits at 640x480
    reset(1280, 800);
    int owner = windowCreate(390, 211, 499, 377, 0, WINDOW_MODAL);
    failButton = nextButton + 3;
    inventoryFilterUiOpen(owner, InventoryFilterUiLayout::Inventory);
    assert(windows.size() == 1 && buttons.empty());
    bool side;
    int category;
    assert(!inventoryFilterUiTakeInput(18000, &side, &category));
    failButton = -1;
    inventoryFilterUiOpen(owner, InventoryFilterUiLayout::Inventory);
    assert(buttons.size() == 8);
    inventoryFilterUiOpen(owner, InventoryFilterUiLayout::Loot);
    assert(windows.size() == 3 && buttons.size() == 16); // reopening leaves no orphan panels
    inventoryFilterUiClose();
    failWindow = nextWindow;
    inventoryFilterUiOpen(owner, InventoryFilterUiLayout::Inventory);
    assert(windows.size() == 1 && buttons.empty());
    inventoryFilterUiOpen(-123, InventoryFilterUiLayout::Inventory);
    assert(windows.size() == 1);
    std::vector<unsigned char> display(600 * 40 + 16, 255);
    inventoryFilterUiDrawDisplay(display.data() + 8, 600, 40);
    assert(std::all_of(display.begin(), display.begin() + 8, [](int c) { return c == 255; }));
    assert(std::all_of(display.end() - 8, display.end(), [](int c) { return c == 255; }));
    assert(std::any_of(display.begin() + 8, display.end() - 8, [](int c) { return c != 255; }));
    std::puts("PASS: 8 panel layouts; exterior dialogue anchoring; large/compact buttons; no initial highlight; repeat-click reset; L1 reset; independent sides; safe palette; CRT bounds; cleanup; allocation failures.");
}
