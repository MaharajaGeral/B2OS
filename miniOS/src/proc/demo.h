#pragma once
#include "kernel/types.h"
// Fungsi demo yang dipanggil dari perintah shell
void demo_thread();         // 2 thread, tugas berbeda, perubahan status tercetak
void demo_sched();          // 2 thread CPU-bound, bergantian karena timer
void demo_race();           // kriteria 4: shared counter tanpa dan dengan mutex
void demo_deadlock();       // Deadlock simulation dan lock ordering
void show_threads();        // perintah 'ps'

