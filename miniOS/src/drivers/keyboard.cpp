
#include "drivers/keyboard.h"
#include "kernel/io.h"
#include "drivers/vga.h"
#include "kernel/types.h"

namespace keyboard {

static const char NORMAL[] =
    "\0\033" "1234567890-=\b\t"
    "qwertyuiop[]\n\0"
    "asdfghjkl;'`\0\\"
    "zxcvbnm,./\0*\0 ";

static const char SHIFTED[] =
    "\0\033" "!@#$%^&*()_+\b\t"
    "QWERTYUIOP{}\n\0"
    "ASDFGHJKL:\"~\0|"
    "ZXCVBNM<>?\0*\0 ";

static bool shift = false;
static bool ext = false;

// Membaca dan menerjemahkan satu tombol keyboard.
static KeyEvent read_event() {
    KeyEvent result;
    result.key = Key::NONE;
    result.character = 0;

    if (!(inb(0x64) & 1)) {
        return result;
    }

    u8 sc = inb(0x60);

    // Prefix tombol extended.
    if (sc == 0xE0) {
        ext = true;
        return result;
    }

    // Tombol extended.
    if (ext) {
        ext = false;

        // Abaikan tombol ketika dilepas.
        if (sc & 0x80) {
            return result;
        }

        switch (sc) {
            case 0x4B:
                result.key = Key::LEFT;
                break;

            case 0x4D:
                result.key = Key::RIGHT;
                break;

            case 0x48:
                result.key = Key::UP;
                break;

            case 0x50:
                result.key = Key::DOWN;
                break;

            case 0x49:
                result.key = Key::PAGE_UP;
                break;

            case 0x51:
                result.key = Key::PAGE_DOWN;
                break;
        }

        return result;
    }

    // Shift ditekan.
    if (sc == 0x2A || sc == 0x36) {
        shift = true;
        return result;
    }

    // Shift dilepas.
    if (sc == 0xAA || sc == 0xB6) {
        shift = false;
        return result;
    }

    // Abaikan tombol release.
    if (sc & 0x80) {
        return result;
    }

    // Abaikan scancode di luar tabel.
    if (sc >= sizeof(NORMAL) - 1) {
        return result;
    }

    char c = shift ? SHIFTED[sc] : NORMAL[sc];

    if (c == '\033') {
        result.key = Key::ESCAPE;
        result.character = c;
    }
    else if (c != 0) {
        result.key = Key::CHARACTER;
        result.character = c;
    }

    return result;
}

// Membaca karakter untuk shell.
char read_char() {
    KeyEvent event = read_event();

    // Pertahankan fitur scroll terminal.
    if (event.key == Key::PAGE_UP) {
        vga::scroll_view(10);
        return 0;
    }

    if (event.key == Key::PAGE_DOWN) {
        vga::scroll_view(-10);
        return 0;
    }

    if (event.key == Key::UP) {
        vga::scroll_view(1);
        return 0;
    }

    if (event.key == Key::DOWN) {
        vga::scroll_view(-1);
        return 0;
    }

    if (event.key == Key::CHARACTER ||
        event.key == Key::ESCAPE) {
        return event.character;
    }

    return 0;
}

// Membaca tombol khusus untuk monitor.
KeyEvent read_key() {
    return read_event();
}

void init() {
    shift = false;
    ext = false;
}

}
