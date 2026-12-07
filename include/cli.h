/**
 * @file cli.h
 * @brief Hilo CLI: lectura de comandos, parsing estricto y validación.
 *
 * Responsable: Integrante 1 (Interfaz y Entradas).
 *
 * Contrato de robustez: NINGUNA entrada del usuario puede terminar el
 * programa ni dejar el mutex tomado. Ante cualquier error se imprime un
 * mensaje [ERROR ...] y se vuelve a pedir el siguiente comando.
 */
#ifndef CLI_H
#define CLI_H

#include <string>

/** Punto de entrada del hilo CLI (firma exigida por pthread_create). */
void* cli_thread_main(void* arg);

/**
 * Ejecuta UNA línea de comando ya leída.
 * @return false si el comando fue "exit" (el hilo debe terminar).
 */
bool cli_execute_line(const std::string& line);

/**
 * Carga un archivo de traza (comando load).
 * Formato por línea:  NOMBRE, BURST, PRIORIDAD, ARRIVAL, TAM_KB
 * (Fase II: TAM_KB es el tamaño del proceso en KB; con él se crea su
 * tabla de páginas en la MMU, vinculada al PCB por el PID.)
 * @return cantidad de procesos cargados (> 0), o -1 si no se cargó nada
 *         (ruta inexistente, carpeta, sin permisos, sin procesos válidos
 *         o sin espacio en la tabla).
 */
int cli_load_workload(const std::string& path);

#endif // CLI_H