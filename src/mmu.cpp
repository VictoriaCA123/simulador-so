/**
 * @file mmu.cpp
 * @brief Implementación de la MMU: paginación bajo demanda con conjunto
 *        residente fijo (3 marcos por proceso) y reemplazo local FIFO / LRU.
 *
 * Todas las funciones asumen que el llamador ya tiene tomado g_kernel.mutex
 * (ver mmu.h). Ninguna imprime ni duerme: solo modifican estructuras.
 */
#include "mmu.h"

#include <climits>
#include <cstdlib>
#include <random>

#include "utils.h"

MMU g_mmu;

/* ------------------------------------------------------------------ */
/*                           Utilidades internas                       */
/* ------------------------------------------------------------------ */

/** Generador de números aleatorios (se siembra una sola vez). */
static std::mt19937& rng() {
    static std::mt19937 gen = [] {
        // SIM_SEED permite repetir exactamente la misma corrida (para pruebas
        // y para el informe). Sin ella se usa una semilla impredecible.
        const char* env = std::getenv("SIM_SEED");
        int seed = 0;
        if (env != nullptr && parse_int(env, 0, INT_MAX, seed) == ParseStatus::OK) {
            return std::mt19937(static_cast<unsigned>(seed));
        }
        std::random_device rd;
        return std::mt19937(rd());
    }();
    return gen;
}

/** Primer marco FREE de la RAM, o -1 si está llena. */
static int find_free_frame() {
    for (int f = 0; f < NUM_FRAMES; ++f) {
        if (g_mmu.frames[f].pid == NO_PID) return f;
    }
    return -1;
}

/**
 * Elige la página víctima entre las RESIDENTES de una tabla, según la
 * política activa:
 *   FIFO -> la de menor load_tick   (cargada hace más tiempo)
 *   LRU  -> la de menor last_access (usada hace más tiempo)
 * Ante empate (no ocurre en la práctica) gana la página de menor número.
 * @return número de página, o -1 si no hay ninguna residente.
 */
static int choose_victim(const PageTable& pt) {
    int victim = -1;
    int best   = INT_MAX;
    for (int p = 0; p < static_cast<int>(pt.entries.size()); ++p) {
        const PageTableEntry& e = pt.entries[p];
        if (!e.present) continue;
        int key = (g_mmu.policy == ReplPolicy::FIFO) ? e.load_tick : e.last_access;
        if (key < best) {
            best   = key;
            victim = p;
        }
    }
    return victim;
}

/** Expulsa `page` de la tabla `pt` (P = 0) y libera su marco. @return el marco liberado. */
static int evict_page(PageTable& pt, int page) {
    PageTableEntry& e = pt.entries[page];
    int frame = e.frame;
    e.present = false;
    e.frame   = -1;
    pt.resident_count--;
    g_mmu.frames[frame] = Frame{};   // FREE
    return frame;
}

/* ------------------------------------------------------------------ */
/*                              API pública                            */
/* ------------------------------------------------------------------ */

const char* policy_to_string(ReplPolicy p) {
    return p == ReplPolicy::FIFO ? "FIFO" : "LRU";
}

int mmu_pages_for(int size_kb) {
    return (size_kb + PAGE_SIZE_KB - 1) / PAGE_SIZE_KB;   // ceil sin usar double
}

bool mmu_register_process_locked(int pid, int size_kb, int burst) {
    if (size_kb < 1 || size_kb > MAX_TAM_KB || burst < 1) return false;
    if (g_mmu.tables.count(pid) != 0) return false;

    PageTable pt;
    pt.size_kb     = size_kb;
    pt.total_pages = mmu_pages_for(size_kb);
    pt.entries.assign(pt.total_pages, PageTableEntry{});   // todas con P = 0

    // Un acceso por cada tick de CPU que el proceso va a consumir.
    std::uniform_int_distribution<int> dist(0, pt.total_pages - 1);
    pt.ref_string.reserve(burst);
    for (int i = 0; i < burst; ++i) pt.ref_string.push_back(dist(rng()));

    g_mmu.tables.emplace(pid, std::move(pt));
    return true;
}

void mmu_access_locked(int pid, int ref_index, int tick) {
    auto it = g_mmu.tables.find(pid);
    if (it == g_mmu.tables.end()) return;
    PageTable& pt = it->second;
    if (pt.released) return;
    if (ref_index < 0 || ref_index >= static_cast<int>(pt.ref_string.size())) return;

    const int page = pt.ref_string[ref_index];
    PageTableEntry& entry = pt.entries[page];

    MemEvent ev;
    ev.tick   = tick;
    ev.pid    = pid;
    ev.page   = page;
    ev.policy = g_mmu.policy;

    /* ---------------- P == 1 : PAGE HIT ---------------- */
    if (entry.present) {
        entry.last_access = tick;   // se mantiene siempre al día: así LRU es
                                    // correcto aunque se cambie de política en caliente
        ev.hit   = true;
        ev.frame = entry.frame;
        g_mmu.hits++;
        g_mmu.log.push_back(ev);
        return;
    }

    /* ---------------- P == 0 : PAGE FAULT ---------------- */
    g_mmu.faults++;
    int frame = -1;

    if (pt.resident_count >= RESIDENT_LIMIT) {
        // Caso normal del enunciado: cuota llena -> reemplazo LOCAL.
        int vpage = choose_victim(pt);
        ev.reason       = EvictReason::QUOTA_FULL;
        ev.victim_pid   = pid;
        ev.victim_page  = vpage;
        ev.victim_frame = pt.entries[vpage].frame;
        frame = evict_page(pt, vpage);
        g_mmu.replacements++;
    } else {
        frame = find_free_frame();
        if (frame < 0) {
            // Caso borde que el enunciado no cubre: con varios procesos
            // (3 marcos c/u) la RAM global de 8 marcos puede agotarse.
            if (pt.resident_count > 0) {
                // El proceso reemplaza una de sus propias páginas.
                int vpage = choose_victim(pt);
                ev.reason       = EvictReason::RAM_FULL_LOCAL;
                ev.victim_pid   = pid;
                ev.victim_page  = vpage;
                ev.victim_frame = pt.entries[vpage].frame;
                frame = evict_page(pt, vpage);
            } else {
                // No tiene ninguna página: se toma un marco del proceso que
                // más marcos ocupa (desempate: menor PID), con la política activa.
                int owner = NO_PID;
                int most  = 0;
                for (auto& kv : g_mmu.tables) {
                    if (kv.first != pid && kv.second.resident_count > most) {
                        most  = kv.second.resident_count;
                        owner = kv.first;
                    }
                }
                if (owner == NO_PID) return;   // imposible: RAM llena implica dueños; defensivo
                PageTable& vt = g_mmu.tables[owner];
                int vpage = choose_victim(vt);
                ev.reason       = EvictReason::RAM_FULL_STEAL;
                ev.victim_pid   = owner;
                ev.victim_page  = vpage;
                ev.victim_frame = vt.entries[vpage].frame;
                frame = evict_page(vt, vpage);
            }
            g_mmu.replacements++;
        }
    }

    // Cargar la página solicitada en `frame`.
    g_mmu.frames[frame] = Frame{pid, page};
    entry.present     = true;
    entry.frame       = frame;
    entry.load_tick   = tick;
    entry.last_access = tick;
    pt.resident_count++;

    ev.hit   = false;
    ev.frame = frame;
    g_mmu.log.push_back(ev);
}

void mmu_free_process_locked(int pid) {
    auto it = g_mmu.tables.find(pid);
    if (it == g_mmu.tables.end()) return;
    PageTable& pt = it->second;

    for (PageTableEntry& e : pt.entries) {
        if (e.present) {
            g_mmu.frames[e.frame] = Frame{};   // FREE
            e.present = false;
            e.frame   = -1;
        }
    }
    pt.resident_count = 0;
    pt.released       = true;
}

void mmu_set_policy_locked(ReplPolicy p) {
    g_mmu.policy = p;
}

int mmu_used_frames_locked() {
    int used = 0;
    for (const Frame& f : g_mmu.frames) {
        if (f.pid != NO_PID) used++;
    }
    return used;
}