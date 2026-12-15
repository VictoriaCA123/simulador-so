
#include <iomanip>
#include <iostream>
#include <vector>
#include <string>


#include "mem_report.h"
#include "mmu.h"
#include "pcb.h"

void report_pagefaults() {
    struct ReportEvent {
        MemEvent event;
        std::string process_name;
    };

    std::vector<ReportEvent> events;
    int hits = 0;
    int faults = 0;
    int replacements = 0;
    {
        KernelLock lock;
        hits = g_mmu.hits;
        faults = g_mmu.faults;
        replacements = g_mmu.replacements;
        events.reserve(g_mmu.log.size());
        for (const MemEvent& event : g_mmu.log) {
            const PCB* process = kernel_find_locked(event.pid);
            events.push_back({ event, process != nullptr ? process->name : "<desconocido>" });
        }
    }

    std::cout << "HISTORIAL DE FALLOS DE PÁGINA Y REEMPLAZOS:\n";
    for (const ReportEvent& row : events) {
        const MemEvent& event = row.event;
        std::cout << "[Tick " << event.tick << "] PID " << event.pid
            << " (" << row.process_name << ") -> Ref Pág " << event.page << " : ";

        if (event.hit) {
            std::cout << "PAGE HIT -> En Marco " << event.frame;
        }
        else if (event.reason == EvictReason::NONE) {
            std::cout << "PAGE FAULT -> Asignado Marco " << event.frame;
        }
        else {
            std::cout << "PAGE FAULT";
            if (event.reason == EvictReason::QUOTA_FULL) {
                std::cout << " (Cuota llena)";
            }
            else {
                std::cout << " (RAM llena)";
            }
            std::cout << " -> REEMPLAZO " << policy_to_string(event.policy) << ": ";
            if (event.reason == EvictReason::RAM_FULL_STEAL) {
                std::cout << "MARCO TOMADO A OTRO PROCESO: ";
            }
            std::cout << "Sale ";
            if (event.victim_pid != event.pid) {
                std::cout << "PID " << event.victim_pid << ", ";
            }
            std::cout << "Pág " << event.victim_page << " (Marco " << event.victim_frame
                << "), Entra Pág " << event.page;
        }
        std::cout << "\n";
    }

    const std::size_t total_references = events.size();
    const double hit_percent = total_references == 0
        ? 0.0 : 100.0 * hits / total_references;
    const double fault_percent = total_references == 0
        ? 0.0 : 100.0 * faults / total_references;

    const std::ios::fmtflags old_flags = std::cout.flags();
    const std::streamsize old_precision = std::cout.precision();
    std::cout << "\nRESUMEN DE MEMORIA:\n"
        << "- Total Referencias : " << total_references << "\n"
        << std::fixed << std::setprecision(1)
        << "- Page Hits         : " << hits << " (" << hit_percent << "%)\n"
        << "- Page Faults       : " << faults << " (" << fault_percent << "%)\n"
        << "- Total Reemplazos  : " << replacements << "\n";
    std::cout.flags(old_flags);
    std::cout.precision(old_precision);
}