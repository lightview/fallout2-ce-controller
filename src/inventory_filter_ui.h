#ifndef FALLOUT_INVENTORY_FILTER_UI_H
#define FALLOUT_INVENTORY_FILTER_UI_H

#include "geometry.h"

namespace fallout {

enum class InventoryFilterUiLayout {
    Inventory,
    Loot,
    Trade,
};

// These functions are called by the owning screen, never by the input pump.
void inventoryFilterUiOpen(int ownerWindow, InventoryFilterUiLayout layout, int anchorWindow = -1);
void inventoryFilterUiClose();
void inventoryFilterUiUpdate(int playerCategory, int targetCategory);
bool inventoryFilterUiTakeInput(int keyCode, bool* targetSide, int* category);
void inventoryFilterUiDrawDisplay(unsigned char* buffer, int width, int height);
bool inventoryFilterUiGetHeaderRect(int ownerWindow, int height, Rect* rect);

} // namespace fallout

#endif
