#include "inventory_filter_ui.h"

#include <algorithm>
#include <cstring>

#include "color.h"
#include "inventory_filter_art.h"
#include "svga.h"
#include "window_manager.h"

namespace fallout {
namespace {

constexpr int kCategoryCount = 8;
constexpr int kButtonWidth = 32;
constexpr int kButtonHeight = 20;
constexpr int kVerticalWidth = 50;
constexpr int kVerticalHeight = 214;
constexpr int kLargeButtonWidth = 48;
constexpr int kLargeButtonHeight = 30;
constexpr int kLargeVerticalWidth = 75;
constexpr int kLargeVerticalHeight = 321;
constexpr int kHorizontalWidth = 292;
constexpr int kHorizontalHeight = 32;
constexpr int kPanelGap = 6;
constexpr int kEventBase = 18000;

struct FilterPanel {
    int window = -1;
    int buttons[kCategoryCount];
    int category = -1;
    bool large = false;
};

FilterPanel gPanels[2];
int gOwnerWindow = -1;
InventoryFilterUiLayout gLayout = InventoryFilterUiLayout::Inventory;
unsigned char gButtonImages[kCategoryCount][3][kButtonWidth * kButtonHeight];
unsigned char gLargeButtonImages[kCategoryCount][3][kLargeButtonWidth * kLargeButtonHeight];
unsigned char gVerticalImage[kVerticalWidth * kVerticalHeight];
unsigned char gLargeVerticalImage[kLargeVerticalWidth * kLargeVerticalHeight];
unsigned char gHorizontalImage[kHorizontalWidth * kHorizontalHeight];
bool gImagesPrepared = false;

void mapImage(const unsigned char* source, unsigned char* dest, int size, const unsigned char* map)
{
    for (int i = 0; i < size; i++) {
        dest[i] = map[source[i]];
    }
}

void enlargeImage(const unsigned char* source, int width, int height, unsigned char* dest)
{
    int destWidth = width * 3 / 2;
    int destHeight = height * 3 / 2;
    for (int y = 0; y < destHeight; y++) {
        for (int x = 0; x < destWidth; x++) {
            dest[y * destWidth + x] = source[(y * 2 / 3) * width + x * 2 / 3];
        }
    }
}

void prepareImages()
{
    unsigned char map[256];
    for (int source = 0; source < 256; source++) {
        int bestDistance = 0x7fffffff;
        int best = 1;
        // Do not map opaque button pixels to transparency or cycling colors.
        for (int target = 1; target < 229; target++) {
            int r = kInventoryFilterPalette[source * 3] / 4 - _cmap[target * 3];
            int g = kInventoryFilterPalette[source * 3 + 1] / 4 - _cmap[target * 3 + 1];
            int b = kInventoryFilterPalette[source * 3 + 2] / 4 - _cmap[target * 3 + 2];
            int distance = r * r + g * g + b * b;
            if (distance < bestDistance) {
                bestDistance = distance;
                best = target;
            }
        }
        map[source] = best;
    }

    for (int category = 0; category < kCategoryCount; category++) {
        for (int state = 0; state < 3; state++) {
            mapImage(kInventoryFilterButtonPixels[category][state],
                gButtonImages[category][state], kButtonWidth * kButtonHeight, map);
            enlargeImage(gButtonImages[category][state], kButtonWidth, kButtonHeight,
                gLargeButtonImages[category][state]);
        }
    }
    mapImage(kInventoryFilterVerticalPixels, gVerticalImage, sizeof(gVerticalImage), map);
    enlargeImage(gVerticalImage, kVerticalWidth, kVerticalHeight, gLargeVerticalImage);
    mapImage(kInventoryFilterHorizontalPixels, gHorizontalImage, sizeof(gHorizontalImage), map);
    gImagesPrepared = true;
}

unsigned char* buttonImage(int category, int state, bool large)
{
    return large ? gLargeButtonImages[category][state] : gButtonImages[category][state];
}

void createPanel(int side, int x, int y, bool vertical, bool large)
{
    FilterPanel& panel = gPanels[side];
    int width = vertical ? (large ? kLargeVerticalWidth : kVerticalWidth) : kHorizontalWidth;
    int height = vertical ? (large ? kLargeVerticalHeight : kVerticalHeight) : kHorizontalHeight;
    panel.large = large;
    panel.window = windowCreate(x, y, width, height, 0, WINDOW_MOVE_ON_TOP);
    if (panel.window == -1) {
        return;
    }

    const unsigned char* background = vertical ? (large ? gLargeVerticalImage : gVerticalImage) : gHorizontalImage;
    std::memcpy(windowGetBuffer(panel.window), background, width * height);
    for (int category = 0; category < kCategoryCount; category++) {
        int buttonX = vertical ? (large ? 14 : 9) : 4 + category * 36;
        int buttonY = vertical ? (large ? 15 + category * 36 : 10 + category * 24) : 6;
        panel.buttons[category] = buttonCreate(panel.window, buttonX, buttonY,
            large ? kLargeButtonWidth : kButtonWidth, large ? kLargeButtonHeight : kButtonHeight,
            -1, -1, -1,
            kEventBase + side * kCategoryCount + category,
            buttonImage(category, 0, large), buttonImage(category, 2, large), buttonImage(category, 1, large), 0);
        if (panel.buttons[category] == -1) {
            // Leave L1 filtering available if the window/button limit was reached.
            windowDestroy(panel.window);
            panel = FilterPanel();
            return;
        }
    }
}

} // namespace

void inventoryFilterUiOpen(int ownerWindow, InventoryFilterUiLayout layout, int anchorWindow)
{
    inventoryFilterUiClose();
    Rect owner;
    if (windowGetRect(ownerWindow, &owner) == -1) {
        return;
    }
    Rect anchor = owner;
    if (anchorWindow != -1 && windowGetRect(anchorWindow, &anchor) == -1) {
        return;
    }
    gOwnerWindow = ownerWindow;
    gLayout = layout;

    int screenWidth = screenGetWidth();
    int screenHeight = screenGetHeight();
    bool dual = layout != InventoryFilterUiLayout::Inventory;
    int margin = dual ? std::min(anchor.left, screenWidth - anchor.right - 1) : anchor.left;
    bool large = margin >= kLargeVerticalWidth && screenHeight >= kLargeVerticalHeight;
    bool vertical = large || margin >= kVerticalWidth;
    int width = vertical ? (large ? kLargeVerticalWidth : kVerticalWidth) : kHorizontalWidth;
    int height = vertical ? (large ? kLargeVerticalHeight : kVerticalHeight) : kHorizontalHeight;
    if (height > screenHeight || (dual ? width * 2 > screenWidth : width > screenWidth)) {
        return;
    }
    // Small screens may have no exterior space around the full dialogue.
    // A compact row is allowed only when it fits below, without covering it.
    if (!vertical && anchor.bottom + 1 + kPanelGap + height > screenHeight) {
        return;
    }

    prepareImages();
    int y = vertical
        ? (layout == InventoryFilterUiLayout::Trade ? anchor.bottom + 1 - height : anchor.top)
        : anchor.bottom + 1 + kPanelGap;
    y = std::clamp(y, 0, screenHeight - height);
    for (int side = 0; side < (dual ? 2 : 1); side++) {
        int x;
        if (vertical) {
            x = side == 0 ? anchor.left - width : anchor.right + 1;
        } else if (dual) {
            x = side * (screenWidth / 2) + (screenWidth / 2 - width) / 2;
        } else {
            x = (screenWidth - width) / 2;
        }
        createPanel(side, x, y, vertical, large);
    }
}

void inventoryFilterUiClose()
{
    for (FilterPanel& panel : gPanels) {
        if (panel.window != -1) {
            windowDestroy(panel.window);
        }
        panel = FilterPanel();
    }
    gOwnerWindow = -1;
}

bool inventoryFilterUiGetHeaderRect(int ownerWindow, int height, Rect* rect)
{
    if (ownerWindow != gOwnerWindow || gLayout != InventoryFilterUiLayout::Inventory
        || gPanels[0].window == -1 || height <= 0) {
        return false;
    }
    Rect owner;
    Rect sidebar;
    if (windowGetRect(ownerWindow, &owner) == -1
        || windowGetRect(gPanels[0].window, &sidebar) == -1
        || sidebar.right + 1 != owner.left || sidebar.top < height) {
        return false;
    }
    // One header spans the real sidebar plus inventory, meeting their top
    // edge exactly. No guessed sidebar width or independent centering.
    *rect = { sidebar.left, sidebar.top - height, owner.right, sidebar.top - 1 };
    return true;
}

void inventoryFilterUiUpdate(int playerCategory, int targetCategory)
{
    int categories[2] = { playerCategory, targetCategory };
    for (int side = 0; side < 2; side++) {
        FilterPanel& panel = gPanels[side];
        if (panel.window == -1) {
            continue;
        }
        int selected = std::clamp(categories[side], 0, kCategoryCount - 1);
        if (panel.category != selected) {
            for (int category = 0; category < kCategoryCount; category++) {
                bool active = selected != 0 && category == selected;
                _win_register_button_image(panel.buttons[category],
                    buttonImage(category, active ? 2 : 0, panel.large),
                    buttonImage(category, 2, panel.large),
                    buttonImage(category, active ? 2 : 1, panel.large), true);
            }
            panel.category = selected;
        }
        // A click in the modal inventory raises it. Restore the palettes
        // above it here, after inputGetInput, so their native buttons stay
        // reachable. This is never called inside quantity/context dialogs.
        windowShow(panel.window);
    }
}

bool inventoryFilterUiTakeInput(int keyCode, bool* targetSide, int* category)
{
    int event = keyCode - kEventBase;
    if (event < 0 || event >= 2 * kCategoryCount) {
        return false;
    }
    int side = event / kCategoryCount;
    if (gPanels[side].window == -1) {
        return false;
    }
    *targetSide = side != 0;
    int clicked = event % kCategoryCount;
    *category = clicked != 0 && clicked == gPanels[side].category ? 0 : clicked;
    return true;
}

void inventoryFilterUiDrawDisplay(unsigned char* buffer, int width, int height)
{
    if (width < 20 || height < 20) {
        return;
    }
    if (!gImagesPrepared) {
        prepareImages();
    }
    // Reuse the metal bezel, with an inset green-black CRT surface. This is
    // a code-drawn game window, not a separately scaled screenshot.
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int sx = x < 8 ? x : (x >= width - 8 ? kVerticalWidth - width + x : 8 + (x - 8) % 34);
            int sy = y < 8 ? y : (y >= height - 8 ? kVerticalHeight - height + y : 8 + (y - 8) % 198);
            unsigned char color = gVerticalImage[sy * kVerticalWidth + sx];
            if (x >= 8 && x < width - 8 && y >= 7 && y < height - 7) {
                color = _colorTable[(1 << 10) | ((y % 2 == 0 ? 2 : 3) << 5) | 1];
                if (x == 8 || y == 7) color = _colorTable[0];
                if (x == width - 9 || y == height - 8) color = _colorTable[(3 << 10) | (6 << 5) | 3];
            }
            buffer[y * width + x] = color;
        }
    }
}

} // namespace fallout
