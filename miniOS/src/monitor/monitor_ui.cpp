#include "monitor/monitor_ui.h"
#include "kernel/types.h"
#include "drivers/vga.h"
#include "drivers/keyboard.h"
#include "proc/thread.h"
#include "proc/scheduler.h"
#include "kernel/cpu.h"
#include "mem/kmalloc.h"
#include "fs/fs.h"
#include "security/access.h"

// Ukuran layar VGA.
namespace {

const int SCREEN_W = 80;
const int SCREEN_H = 25;

// Warna VGA.
const u8 COLOR_BG      = 0x17;
const u8 COLOR_HEADER  = 0x1F;
const u8 COLOR_TAB     = 0x70;
const u8 COLOR_ACTIVE  = 0x2F;
const u8 COLOR_TEXT    = 0x07;
const u8 COLOR_MUTED   = 0x08;

const int TAB_COUNT = 5;

const char* TAB_NAMES[TAB_COUNT] = {
    "OVERVIEW",
    "THREADS",
    "MEMORY",
    "FILESYSTEM",
    "ACCESS"
};

int active_tab = 0;

// Menggambar satu karakter.
void draw_char(int row, int col, char c, u8 color) {
    vga::screen_putc(row, col, c, color);
}

// Menggambar teks.
void draw_text(int row, int col, const char* text, u8 color) {
    if (!text) return;

    for (int i = 0; text[i] != '\0' && col + i < SCREEN_W; i++) {
        if (col + i >= 0) {
            draw_char(row, col + i, text[i], color);
        }
    }
}

// Menggambar garis horizontal.
void draw_line(int row, char c, u8 color) {
    for (int col = 0; col < SCREEN_W; col++) {
        draw_char(row, col, c, color);
    }
}

// Menggambar seluruh header.
void draw_header() {
    draw_line(0, ' ', COLOR_HEADER);

    draw_text(0, 2, "B2OS SYSTEM MONITOR", COLOR_HEADER);
    draw_text(0, 57, "KERNEL: i386", COLOR_HEADER);
}

// Menggambar navigasi tab.
void draw_tabs() {
    draw_line(2, ' ', COLOR_TAB);

    int col = 2;

    for (int i = 0; i < TAB_COUNT; i++) {
        u8 color = (i == active_tab) ? COLOR_ACTIVE : COLOR_TAB;

        draw_text(2, col, "[ ", color);
        draw_text(2, col + 2, TAB_NAMES[i], color);

        int length = 0;
        while (TAB_NAMES[i][length] != '\0') {
            length++;
        }

        draw_text(2, col + 2 + length, " ]", color);

        col += length + 7;
    }
}

// Menggambar isi halaman Overview.
void draw_overview() {
    draw_text(5, 2, "SYSTEM OVERVIEW", COLOR_HEADER);

    draw_text(7, 2, "Welcome to B2OS System Monitor.", COLOR_TEXT);
    draw_text(9, 2, "This page displays system information.", COLOR_TEXT);

    draw_text(12, 2, "System Status", COLOR_HEADER);
    draw_text(14, 4, "Kernel       : B2OS", COLOR_TEXT);
    draw_text(15, 4, "Architecture : x86 (32-bit)", COLOR_TEXT);
    draw_text(16, 4, "Display      : VGA Text Mode", COLOR_TEXT);
    draw_text(17, 4, "Scheduler    : Round Robin", COLOR_TEXT);
}


void draw_number(int row, int col, u32 number, u8 color) {
    char buffer[11];
    int length = 0;

    if (number == 0) {
        draw_char(row, col, '0', color);
        return;
    }

    while (number > 0 && length < 10) {
        buffer[length++] = '0' + (number % 10);
        number /= 10;
    }

    for (int i = 0; i < length; i++) {
        draw_char(row, col + i, buffer[length - 1 - i], color);
    }
}

// Menggambar isi halaman Threads.
void draw_threads() {
    // Menyimpan data thread sementara agar proses menggambar
    // tidak perlu membaca tabel scheduler terus-menerus.
    struct ThreadInfo {
        u32 id;
        char name[16];
        ThreadState state;
        u32 ticks;
    };

    ThreadInfo info[thread::MAX];
    int count = 0;

    int running = 0;
    int ready = 0;
    int waiting = 0;
    int terminated = 0;

    // Ambil snapshot tabel thread dengan interrupt dinonaktifkan.
    u32 flags = irq_save();

    for (int i = 0; i < thread::MAX; i++) {
        Thread* t = thread::at(i);

        if (!t || t->state == ThreadState::UNUSED) {
            continue;
        }

        info[count].id = t->id;
        info[count].state = t->state;
        info[count].ticks = t->cpu_ticks;

        for (int j = 0; j < 15; j++) {
            info[count].name[j] = t->name[j];

            if (t->name[j] == '\0') {
                break;
            }
        }
        info[count].name[15] = '\0';

        if (t->state == ThreadState::RUNNING) running++;
        else if (t->state == ThreadState::READY) ready++;
        else if (t->state == ThreadState::WAITING) waiting++;
        else if (t->state == ThreadState::TERMINATED) terminated++;

        count++;
    }

    irq_restore(flags);

    // Judul halaman.
    draw_text(5, 2, "THREAD MONITOR", COLOR_HEADER);

    // Ringkasan thread.
    draw_text(7, 2, "TOTAL:", COLOR_HEADER);
    draw_number(7, 9, count, COLOR_TEXT);

    draw_text(7, 17, "RUNNING:", COLOR_HEADER);
    draw_number(7, 26, running, COLOR_TEXT);

    draw_text(7, 35, "READY:", COLOR_HEADER);
    draw_number(7, 42, ready, COLOR_TEXT);

    draw_text(7, 51, "WAITING:", COLOR_HEADER);
    draw_number(7, 60, waiting, COLOR_TEXT);

    draw_text(8, 2, "TERMINATED:", COLOR_HEADER);
    draw_number(8, 14, terminated, COLOR_TEXT);

    // Header tabel.
    draw_text(10, 2, "ID", COLOR_HEADER);
    draw_text(10, 10, "THREAD NAME", COLOR_HEADER);
    draw_text(10, 34, "THREAD STATE", COLOR_HEADER);
    draw_text(10, 57, "CPU TICKS", COLOR_HEADER);

    draw_line(11, '-', COLOR_MUTED);

    // Isi tabel thread.
    int max_rows = 10;

    for (int i = 0; i < count && i < max_rows; i++) {
        int row = 12 + i;

        draw_number(row, 2, info[i].id, COLOR_TEXT);
        draw_text(row, 10, info[i].name, COLOR_TEXT);
        draw_text(row, 34, thread::state_name(info[i].state), COLOR_TEXT);
        draw_number(row, 57, info[i].ticks, COLOR_TEXT);
    }

    if (count == 0) {
        draw_text(12, 2, "No thread available.", COLOR_MUTED);
    }

    // Informasi scheduler.
    draw_text(22, 2, "SCHEDULER: ROUND ROBIN", COLOR_HEADER);
    draw_text(22, 36, "QUANTUM:", COLOR_HEADER);
    draw_number(22, 45, sched::QUANTUM, COLOR_TEXT);
    draw_text(22, 54, "ticks", COLOR_TEXT);
}

void draw_memory() {
    // Mengambil statistik heap.
    u32 total = (u32)mem::total();
    u32 used = (u32)mem::used_bytes();
    u32 free_mem = (u32)mem::free_bytes();
    u32 largest = (u32)mem::largest_free();

    u32 blocks = mem::block_count();
    u32 used_blocks = mem::used_blocks();

    u32 alloc_ok = mem::alloc_ok();
    u32 alloc_fail = mem::alloc_fail();
    u32 free_ok = mem::free_ok();
    u32 free_bad = mem::free_bad();

    u32 percent = total ? (used * 100) / total : 0;

    // Judul.
    draw_text(5, 2, "MEMORY MONITOR", COLOR_HEADER);

    // Ringkasan kapasitas.
    draw_text(7, 2, "HEAP TOTAL :", COLOR_HEADER);
    draw_number(7, 17, total, COLOR_TEXT);
    draw_text(7, 24, "bytes", COLOR_TEXT);

    draw_text(9, 2, "USED MEMORY:", COLOR_HEADER);
    draw_number(9, 17, used, COLOR_TEXT);
    draw_text(9, 24, "bytes", COLOR_TEXT);

    draw_text(10, 2, "FREE MEMORY:", COLOR_HEADER);
    draw_number(10, 17, free_mem, COLOR_TEXT);
    draw_text(10, 24, "bytes", COLOR_TEXT);

    // Persentase penggunaan heap.
    draw_text(12, 2, "MEMORY USAGE:", COLOR_HEADER);
    draw_number(12, 17, percent, COLOR_TEXT);
    draw_text(12, 21, "%", COLOR_TEXT);

    // Progress bar.
    const int BAR_WIDTH = 40;
    int filled = (percent * BAR_WIDTH) / 100;

    draw_text(14, 2, "[", COLOR_TEXT);

    for (int i = 0; i < BAR_WIDTH; i++) {
        draw_char(
            14,
            3 + i,
            i < filled ? '#' : '-',
            i < filled ? COLOR_ACTIVE : COLOR_MUTED
        );
    }

    draw_char(14, 43, ']', COLOR_TEXT);

    // Informasi blok memori.
    draw_text(16, 2, "BLOCK INFORMATION", COLOR_HEADER);

    draw_text(17, 4, "Total Blocks       :", COLOR_TEXT);
    draw_number(17, 25, blocks, COLOR_TEXT);

    draw_text(18, 4, "Used Blocks        :", COLOR_TEXT);
    draw_number(18, 25, used_blocks, COLOR_TEXT);

    draw_text(19, 4, "Largest Free Block :", COLOR_TEXT);
    draw_number(19, 25, largest, COLOR_TEXT);
    draw_text(19, 34, "bytes", COLOR_TEXT);

    // Statistik alokasi dan dealokasi.
    draw_text(20, 2, "ALLOCATION STATISTICS", COLOR_HEADER);

    draw_text(21, 4, "Alloc OK / Failed  :", COLOR_TEXT);
    draw_number(21, 25, alloc_ok, COLOR_TEXT);
    draw_text(21, 34, "/", COLOR_TEXT);
    draw_number(21, 36, alloc_fail, COLOR_TEXT);

    draw_text(22, 4, "Free OK / Invalid  :", COLOR_TEXT);
    draw_number(22, 25, free_ok, COLOR_TEXT);
    draw_text(22, 34, "/", COLOR_TEXT);
    draw_number(22, 36, free_bad, COLOR_TEXT);
}

void draw_filesystem() {
    struct FileInfo {
        char name[FS_NAME_MAX];
        u32 size;
        u8 owner;
        u8 flags;
    };

    FileInfo info[FS_MAX_FILES];

    int count = 0;
    int admin_only = 0;
    u32 total_size = 0;

    // Ambil snapshot data RAMFS.
    u32 flags = irq_save();

    for (int i = 0; i < FS_MAX_FILES; i++) {
        const FsFile* file = fs::at(i);

        if (!file) continue;

        int j = 0;

        while (j < FS_NAME_MAX - 1 &&
               file->name[j] != '\0') {
            info[count].name[j] = file->name[j];
            j++;
        }

        info[count].name[j] = '\0';

        info[count].size = file->size;
        info[count].owner = file->owner;
        info[count].flags = file->flags;

        total_size += file->size;

        if (file->flags & FS_ADMIN_ONLY) {
            admin_only++;
        }

        count++;
    }

    irq_restore(flags);

    // Statistik filesystem.
    draw_text(5, 2, "FILESYSTEM MONITOR", COLOR_HEADER);

    draw_text(7, 2, "FILESYSTEM :", COLOR_HEADER);
    draw_text(7, 17, "RAMFS", COLOR_TEXT);

    draw_text(8, 2, "TOTAL FILES :", COLOR_HEADER);
    draw_number(8, 17, count, COLOR_TEXT);
    draw_text(8, 21, "/", COLOR_TEXT);
    draw_number(8, 23, FS_MAX_FILES, COLOR_TEXT);

    draw_text(9, 2, "FREE SLOTS  :", COLOR_HEADER);
    draw_number(9, 17, FS_MAX_FILES - count, COLOR_TEXT);

    draw_text(10, 2, "CONTENT SIZE:", COLOR_HEADER);
    draw_number(10, 17, total_size, COLOR_TEXT);
    draw_text(10, 25, "bytes", COLOR_TEXT);

    // Daftar file.
    draw_text(12, 2, "STORED FILES", COLOR_HEADER);

    draw_text(13, 2, "FILE NAME", COLOR_HEADER);
    draw_text(13, 34, "SIZE", COLOR_HEADER);
    draw_text(13, 48, "OWNER", COLOR_HEADER);
    draw_text(13, 62, "ACCESS", COLOR_HEADER);

    draw_line(14, '-', COLOR_MUTED);

    int max_rows = 7;

    for (int i = 0; i < count && i < max_rows; i++) {
        int row = 15 + i;

        draw_text(row, 2, info[i].name, COLOR_TEXT);

        draw_number(row, 34, info[i].size, COLOR_TEXT);
        draw_text(row, 43, "B", COLOR_TEXT);

        if (info[i].owner == access::UID_ADMIN) {
            draw_text(row, 48, "ADMIN", COLOR_TEXT);
        }
        else {
            draw_text(row, 48, "USER", COLOR_TEXT);
        }

        if (info[i].flags & FS_ADMIN_ONLY) {
            draw_text(row, 62, "ADMIN", COLOR_TEXT);
        }
        else {
            draw_text(row, 62, "PUBLIC", COLOR_TEXT);
        }
    }

    if (count == 0) {
        draw_text(15, 2, "No files available.", COLOR_MUTED);
    }

    if (count > max_rows) {
        draw_text(22, 2, "More files exist but are not displayed.", COLOR_MUTED);
    }

    draw_text(22, 48, "ADMIN ONLY:", COLOR_HEADER);
    draw_number(22, 61, admin_only, COLOR_TEXT);
}
void draw_access() {
    u8 uid = access::current_uid();
    const char* username = access::current_name();

    draw_text(5, 2, "ACCESS CONTROL MONITOR", COLOR_HEADER);

    // Informasi pengguna aktif
    draw_text(7, 2, "ACTIVE USER :", COLOR_HEADER);
    draw_text(7, 18, username, COLOR_TEXT);

    draw_text(8, 2, "USER ID     :", COLOR_HEADER);
    draw_number(8, 18, uid, COLOR_TEXT);

    draw_text(9, 2, "ROLE        :", COLOR_HEADER);

    if (uid == access::UID_ADMIN)
        draw_text(9, 18, "ADMINISTRATOR", COLOR_TEXT);
    else
        draw_text(9, 18, "STANDARD USER", COLOR_TEXT);

    // Matriks izin operasi untuk pengguna aktif
    draw_text(11, 2, "PERMISSION MATRIX", COLOR_HEADER);

    draw_text(12, 2, "OPERATION", COLOR_HEADER);
    draw_text(12, 25, "STATUS", COLOR_HEADER);

    draw_line(13, '-', COLOR_MUTED);

    draw_text(14, 2, "READ", COLOR_TEXT);
    draw_text(14, 25,
        access::allowed(Op::READ, access::UID_USER, 0)
            ? "ALLOWED" : "DENIED",
        COLOR_TEXT);

    draw_text(15, 2, "CREATE", COLOR_TEXT);
    draw_text(15, 25,
        access::allowed(Op::CREATE, access::UID_USER, 0)
            ? "ALLOWED" : "DENIED",
        COLOR_TEXT);

    draw_text(16, 2, "WRITE", COLOR_TEXT);
    draw_text(16, 25,
        access::allowed(Op::WRITE, access::UID_USER, 0)
            ? "ALLOWED" : "DENIED",
        COLOR_TEXT);

    draw_text(17, 2, "DELETE", COLOR_TEXT);
    draw_text(17, 25,
        access::allowed(Op::DELETE, access::UID_USER, 0)
            ? "ALLOWED" : "DENIED",
        COLOR_TEXT);

    // Pengujian file khusus admin
    draw_text(19, 2, "ADMIN-ONLY FILE", COLOR_HEADER);

    draw_text(20, 2, "READ ACCESS :", COLOR_TEXT);
    draw_text(20, 25,
        access::allowed(Op::READ, access::UID_ADMIN, FS_ADMIN_ONLY)
            ? "ALLOWED" : "DENIED",
        COLOR_TEXT);

    draw_text(22, 2, "Access policy is enforced by the kernel.", COLOR_MUTED);
}

// Menggambar footer.
void draw_footer() {
    draw_line(23, ' ', COLOR_TAB);

    draw_text(23, 2, "LEFT / RIGHT : Switch Tab", COLOR_TAB);
    draw_text(23, 55, "ESC : Exit Monitor", COLOR_TAB);
}

// Menggambar halaman sesuai tab aktif.
void draw_page() {
    // Bersihkan seluruh area monitor sebelum menggambar halaman.
    for (int r = 0; r < SCREEN_H; r++) {
        for (int c = 0; c < SCREEN_W; c++) {
            draw_char(r, c, ' ', COLOR_BG);
        }
    }

    draw_header();
    draw_tabs();

    draw_line(3, '-', COLOR_MUTED);

    if (active_tab == 0) {
    draw_overview();
    }
    else if (active_tab == 1) {
        draw_threads();
    }
    else if (active_tab == 2) {
        draw_memory();
    }else if (active_tab == 3) {
        draw_filesystem();
    }
    else if (active_tab == 4) {
        draw_access();
    }

    draw_footer();
}

} // namespace

namespace monitor_ui {

// Membuka System Monitor.

void open() {
    active_tab = 0;

    vga::begin_screen_session();

    draw_page();

    bool running = true;
    u32 refresh_elapsed = 0;

    while (running) {
        KeyEvent event = keyboard::read_key();

        switch (event.key) {
            case Key::LEFT:
                active_tab--;

                if (active_tab < 0) {
                    active_tab = TAB_COUNT - 1;
                }

                draw_page();
                refresh_elapsed = 0;
                break;

            case Key::RIGHT:
                active_tab++;

                if (active_tab >= TAB_COUNT) {
                    active_tab = 0;
                }

                draw_page();
                refresh_elapsed = 0;
                break;

            case Key::ESCAPE:
                running = false;
                break;

            default:
                break;
        }

        // Beri kesempatan scheduler menjalankan thread lain.
        sched::sleep_ms(10);

        // Refresh halaman setiap kurang lebih 500 ms.
        refresh_elapsed += 10;

        if (refresh_elapsed >= 500) {
            if (active_tab == 1 ||
                active_tab == 2 ||
                active_tab == 3 ||
                active_tab == 4) {
                draw_page();
            }

            refresh_elapsed = 0;
        }
    }

    vga::end_screen_session();
}

}
