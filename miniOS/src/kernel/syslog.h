
#pragma once
#include "kernel/types.h"

// Log kernel untuk memperlihatkan fitur OS yang bekerja saat aplikasi dipakai.
// Perintah shell 'syslog on|off' memanggil syslog::enable().
// Semua fungsi log DIAM bila syslog mati, dan tidak memanggil kmalloc.
// Format keluaran: "[TAG   ] pesan"

namespace syslog {
    void enable(bool on);
    bool enabled();

    void log(const char* tag, const char* msg);
    void log_s(const char* tag, const char* msg, const char* text);
    void log_n(const char* tag, const char* msg, u32 n);

    void log_who(const char* tag, const char* who, const char* msg, const char* text);
}
