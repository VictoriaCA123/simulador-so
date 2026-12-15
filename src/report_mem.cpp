/**
 * @file report_mem.cpp
 * @brief Comando `mem`: mapa físico de la memoria principal.
 * Responsable: Integrante 2.
 */
#include <iomanip>
#include <iostream>
#include <string>
#include "mem_report.h"
#include "mmu.h"
#include "pcb.h"

/**
 * Rellena `s` con espacios hasta que ocupe `ancho` columnas en pantalla.
 * Cuenta caracteres visibles, no bytes: la "á" de "Pág" ocupa 2 bytes en
 * UTF-8 pero se ve como 1 sola letra.
 */
static std::string rellenar(const std::string& s, size_t ancho) {
    size_t visibles = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80) visibles++; // los bytes 10xxxxxx son "continuación"
    return visibles >= ancho ? s : s + std::string(ancho - visibles, ' ');
}

/** Devuelve "[FREE]" o "[PID <pid> - Pág <page>]" para un marco. */
static std::string texto_marco(const Frame& f) {
    if (f.pid == NO_PID) return "[FREE]";
    return "[PID " + std::to_string(f.pid) + " - Pág " + std::to_string(f.page) + "]";
}

/** Devuelve "Marco 03 : [....]" para el marco número i (número con 2 dígitos). */
static std::string linea_marco(int i, const Frame& f) {
    std::string num = (i < 10 ? "0" : "") + std::to_string(i);
    return "Marco " + num + " : " + texto_marco(f);
}

void report_mem() {
    // 1) Copiar los datos compartidos dentro del lock (aquí NO se imprime).
    Frame frames[NUM_FRAMES];
    ReplPolicy policy;
    int usados;
    {
        KernelLock lock;
        for (int i = 0; i < NUM_FRAMES; ++i) frames[i] = g_mmu.frames[i];
        policy = g_mmu.policy;
        usados = mmu_used_frames_locked();
    }

    // 2) Imprimir con la copia local, ya sin el lock.
    const std::string linea(50, '=');
    std::cout << linea << "\n"
              << "MAPA DE MEMORIA PRINCIPAL (" << RAM_SIZE_KB << " KB / "
              << NUM_FRAMES << " Marcos de " << PAGE_SIZE_KB << " KB)\n"
              << "Política de Reemplazo: " << policy_to_string(policy)
              << " | Conjunto Residente: " << RESIDENT_LIMIT << " marcos\n"
              << linea << "\n";

    // Dos columnas: la fila i muestra el marco i y el marco i + mitad.
    const int mitad = NUM_FRAMES / 2;
    for (int i = 0; i < mitad; ++i) {
        std::cout << rellenar(linea_marco(i, frames[i]), 30)
                  << linea_marco(i + mitad, frames[i + mitad]) << "\n";
    }

    // 3) Porcentaje de ocupación con 2 decimales.
    const double porcentaje = 100.0 * usados / NUM_FRAMES;
    const std::ios::fmtflags old_flags = std::cout.flags(); // guardar formato
    const std::streamsize old_prec = std::cout.precision();
    std::cout << linea << "\n"
              << "Marcos Ocupados: " << usados << " / " << NUM_FRAMES << " ("
              << std::fixed << std::setprecision(2) << porcentaje << "%)\n";
    std::cout.flags(old_flags); // restaurar formato
    std::cout.precision(old_prec);
}