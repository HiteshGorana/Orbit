#pragma once

static void styleIndicator(id button) {
    if (!button)
        return;
    ONE(void, button, "setAccessibilityLabel:", id, STR(ORBIT_NAME));
    ONE(void, button, "setImage:", id, indicatorImageAtSize(16.));
    if (!countdown[0] && !scratchpadVisible()) {
        ONE(void, button, "setTitle:", id, STR(""));
        ONE(void, button, "setImagePosition:", long, 1); // NSImageOnly
    }
}
