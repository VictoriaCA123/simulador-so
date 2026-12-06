/**
 * @file report.h
 * @brief Visualización (ps, pcb, gantt, stats, pagetable) y registro de métricas.
 */
#ifndef REPORT_H
#define REPORT_H

/** Tabla de todos los procesos (formato sección 5 del enunciado). */
void report_ps();

/** Detalle del PCB. @return false si el PID no existe (la CLI imprime el error). */
bool report_pcb(int pid);

/** Diagrama de Gantt en texto: [0-2s: P1] -> [2-4s: P2] -> ... */
void report_gantt();

/** Promedios de WT, TAT, RT y % de uso de CPU. */
void report_stats();

/** Fase II: tabla de páginas de un proceso. @return false si el PID no existe. */
bool report_pagetable(int pid);

/**
 * Registra que en el tick actual ejecutó `pid` (NO_PID = IDLE).
 * Si es el mismo pid que el último tramo, lo extiende en vez de crear otro.
 * La llama el hilo CPU dentro de cpu_tick_locked(). REQUIERE lock.
 */
void gantt_record_locked(int pid);

#endif // REPORT_H