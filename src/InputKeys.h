#pragma once

#include "kxui/Input.h"

namespace kxui::details
{
    // The key a number of places after first, for ranges such as F1 to F12.
    Key offset_key(Key first, int offset);

    // The key that types an ASCII character without Shift, or Unknown. Letters can have either case.
    Key find_character_key(char32_t character);

    // Whether the key can also arrive as text, so that it belongs to a focused text field.
    bool types_text(const KeyPressed& event);
}
