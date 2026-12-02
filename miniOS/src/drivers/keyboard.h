#pragma once

#include "kernel/types.h"

enum class Key : u8 {
    NONE,
    CHARACTER,
    ESCAPE,
    LEFT,
    RIGHT,
    UP,
    DOWN,
    PAGE_UP,
    PAGE_DOWN
};

struct KeyEvent {
    Key key;
    char character;
};

namespace keyboard {
    void init();

    // Untuk input shell yang sudah ada.
    char read_char();

    // Untuk membaca tombol khusus, termasuk tombol panah.
    KeyEvent read_key();
}
