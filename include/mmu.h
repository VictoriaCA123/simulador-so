/**
 * @file mmu.h
 * @brief Subsistema de memoria (Fase II): RAM paginada, tablas de páginas y
 *        reemplazo local FIFO / LRU.
 *
 * 
 */
#ifndef MMU_H
#define MMU_H

#include <map>
#include <string>
#include <vector>

#include "pcb.h"

/* ------------------- Parámetros fijos de la arquitectura ------------------- */
constexpr int RAM_SIZE_KB     = 64;                          ///< Capacidad total de RAM
constexpr int PAGE_SIZE_KB    = 8;                           ///< Tamaño de página = tamaño de marco
constexpr int NUM_FRAMES      = RAM_SIZE_KB / PAGE_SIZE_KB;  ///< 8 marcos (0..7)
constexpr int RESIDENT_LIMIT  = 3;                           ///< Máx. marcos por proceso
constexpr int MAX_TAM_KB      = 8192;                        ///< Límite defensivo (1024 páginas)

/** Políticas de reemplazo de páginas. */
enum class ReplPolicy { FIFO, LRU };

/** Una entrada de la tabla de páginas (una por página lógica). */
struct PageTableEntry {
    int  frame       = -1;     ///< Marco físico asignado (-1 si no está en RAM)
    bool present     = false;  ///< Bit de presencia P
    int  load_tick   = -1;     ///< Tick en que se cargó (usado por FIFO)
    int  last_access = -1;     ///< Tick del último acceso (usado por LRU)
};

/** Tabla de páginas de UN proceso, junto con su cadena de referencias. */
struct PageTable {
    int size_kb        = 0;    ///< Tamaño del proceso en KB
    int total_pages    = 0;    ///< ceil(size_kb / 8)
    int resident_count = 0;    ///< Páginas actualmente en RAM (<= RESIDENT_LIMIT)
    bool released      = false;///< true cuando el proceso terminó y se liberaron sus marcos
    std::vector<PageTableEntry> entries;   ///< entries[página lógica]
    std::vector<int>            ref_string;///< Referencias aleatorias (largo = burst)
};

/** Un marco físico de la RAM. */
struct Frame {
    int pid  = NO_PID;   ///< Dueño (NO_PID = FREE)
    int page = -1;       ///< Página lógica que contiene
};

/** Motivo por el que se expulsó una página. */
enum class EvictReason {
    NONE,            ///< No hubo expulsión (hit o carga en marco libre)
    QUOTA_FULL,      ///< El proceso ya tenía sus 3 marcos (caso normal del enunciado)
    RAM_FULL_LOCAL,  ///< RAM llena y el proceso (con < 3 marcos) reemplaza una propia
    RAM_FULL_STEAL   ///< RAM llena y el proceso no tenía páginas: se toma un marco ajeno
};

/** Un evento de acceso a memoria (hit, fallo o reemplazo). */
struct MemEvent {
    int         tick         = 0;
    int         pid          = NO_PID;
    int         page         = -1;
    bool        hit          = false;
    int         frame        = -1;     ///< Marco usado (hit: donde estaba; fault: donde se cargó)
    ReplPolicy  policy       = ReplPolicy::FIFO;
    EvictReason reason       = EvictReason::NONE;
    int         victim_pid   = NO_PID; ///< Datos de la víctima (solo si reason != NONE)
    int         victim_page  = -1;
    int         victim_frame = -1;
};

/** Estado completo del subsistema de memoria. */
struct MMU {
    Frame                  frames[NUM_FRAMES];
    std::map<int, PageTable> tables;      ///< PID -> PageTable
    ReplPolicy             policy = ReplPolicy::FIFO;
    std::vector<MemEvent>  log;           ///< Historial cronológico
    int hits         = 0;
    int faults       = 0;
    int replacements = 0;
};

/** Única instancia global (definida en mmu.cpp). Protegida por g_kernel.mutex. */
extern MMU g_mmu;

/** Cantidad de páginas de un proceso de `size_kb` KB: ceil(size_kb / 8). */
int mmu_pages_for(int size_kb);

/**
 * Registra un proceso en la MMU: crea su PageTable (todas las páginas con
 * P = 0) y genera su secuencia aleatoria de `burst` referencias.
 * Si el entorno define SIM_SEED (entero) la secuencia es reproducible.
 * REQUIERE lock. @return false si el PID ya estaba registrado.
 */
bool mmu_register_process_locked(int pid, int size_kb, int burst);

/**
 * Ejecuta UN acceso a memoria del proceso `pid` (la referencia número
 * `ref_index` de su cadena) en el tick `tick`. Resuelve hit / fallo /
 * reemplazo y lo anota en el historial. Ignora (sin fallar) PIDs o índices
 * inválidos. REQUIERE lock.
 */
void mmu_access_locked(int pid, int ref_index, int tick);

/** Libera todos los marcos del proceso (pasan a FREE) y pone P = 0. REQUIERE lock. */
void mmu_free_process_locked(int pid);

/** Cambia la política de reemplazo. REQUIERE lock. */
void mmu_set_policy_locked(ReplPolicy p);

/** "FIFO" o "LRU". */
const char* policy_to_string(ReplPolicy p);

/** Marcos ocupados actualmente. REQUIERE lock. */
int mmu_used_frames_locked();

#endif // MMU_H