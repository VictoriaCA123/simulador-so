# Simulador de Kernel y Gestor de Procesos (Fase I + II)

Shell interactiva + motor de planificación (RR / SRTF) con hilos POSIX, más un
subsistema de **memoria paginada bajo demanda (MMU)** con reemplazo FIFO / LRU.

## Compilar y ejecutar
```bash
make          # compila ./simulador
./simulador   # ejecuta
make debug    # AddressSanitizer + UBSan: detecta segfaults y accesos inválidos
make tsan     # ThreadSanitizer: detecta condiciones de carrera
make clean
```

## Fase II: memoria
Arquitectura fija (constantes en `include/mmu.h`): RAM 64 KB, páginas/marcos de
8 KB (8 marcos, 0..7), máximo 3 marcos por proceso, política inicial FIFO.

| Comando | Descripción |
|---|---|
| `create <nombre> <burst> <tam_kb> [prio]` | Crea el PCB y su tabla de páginas en la MMU |
| `load <archivo>` | Columnas: `NOMBRE, BURST, PRIO, ARRIVAL, TAM_KB` |
| `set_repl <FIFO\|LRU>` | Cambia el algoritmo de reemplazo |
| `mem` | Mapa físico de los 8 marcos |
| `pagetable <PID>` | Tabla de páginas + secuencia de referencias |
| `pagefaults` | Historial de hits / faults / reemplazos y resumen |

Cada proceso recibe, al crearse, una secuencia **aleatoria** de `burst`
referencias en `[0, total_paginas-1]`. Para repetir exactamente una corrida
(pruebas, capturas del informe): `SIM_SEED=7 ./simulador`.

Los ticks de los eventos de memoria cuentan desde 1 (instante en que *termina*
el tick, igual que `finish_time`).

### Casos que el enunciado no define (decisión de diseño)
Con 8 marcos y 3 por proceso, 3 procesos simultáneos podrían pedir 9 marcos.
Si un proceso tiene < 3 marcos y la RAM está llena:
1. si ya tiene alguna página, reemplaza una **propia** (`RAM llena`);
2. si no tiene ninguna, toma un marco del proceso que más marcos ocupa
   (víctima elegida con la política activa) y se anota como `MARCO TOMADO A OTRO PROCESO`.

## Pruebas rápidas
```bash
./simulador < tests/ataques.txt          # entradas maliciosas Fase I
./simulador < tests/ataques_fase2.txt    # entradas maliciosas Fase II
```
* Escenario 1 (manual): `set_sched RR 2`, `create Proc_A 5 32 1`, `create Proc_B 3 16 2`,
  `pagetable 1`, `start`, `pause` (tick 3), `mem`, `pagetable 1`, `start`, `pagefaults`.
* Escenario 2 (lote): `set_repl LRU`, `set_sched SRTF`, `load tests/prueba_mem.txt`, `start`, `pagefaults`.
* `tests/workload_malo.txt`: archivo con líneas inválidas a propósito (formato viejo de 4 columnas incluido).

## Estructura
| Archivo | Responsable | Contenido |
|---|---|---|
| `include/pcb.h`, `src/pcb.cpp` | Integrante 3 | PCB (sin cambios en Fase II), colas, mutex, `KernelLock` |
| `src/main.cpp` | Integrante 3 | Crea/une los hilos, apagado limpio |
| `include/report.h`, `src/report.cpp` | Integrante 3 / Viki | `ps`, `pcb`, `gantt`, `stats`, `pagetable` |
| `include/cli.h`, `src/cli.cpp` | Integrante 1 / Viki | Hilo CLI, validación, `load`, comandos de memoria |
| `include/utils.h`, `src/utils.cpp` | Integrante 1 | `parse_int`, `tokenize`, `trim` |
| `include/cpu.h`, `src/cpu.cpp` | Integrante 2 / Viki | Hilo CPU, RR, SRTF; llama a la MMU en cada tick |
| `include/mmu.h`, `src/mmu.cpp` | Viki (Fase II) | `MMU`, `PageTable`, `PageTableEntry`, FIFO/LRU |
| `include/mem_report.h`, `src/report_mem.cpp` | Integrante 2 (Fase II) | Comando `mem` |
| `src/report_pagefaults.cpp` | Integrante 3 (Fase II) | Comando `pagefaults` |

## Reglas del equipo
1. Todo acceso a `g_kernel` **y a `g_mmu`** va dentro de `{ KernelLock lock; ... }`.
2. Funciones `*_locked` asumen el lock tomado: no volver a tomarlo dentro.
3. Las colas guardan PIDs, nunca punteros. La MMU se vincula al proceso **solo por PID**.
4. Nada de `sleep`/`getline` con el lock tomado. El hilo CPU no imprime.
5. Prohibido `atoi`, `stoi`, `cin >> int`: usar `parse_int()`.
6. Cada uno trabaja en su rama y abre Pull Request a `main`.