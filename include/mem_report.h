/**
 * @file mem_report.h
 * @brief Comandos de visualización de memoria que implementan los integrantes 2 y 3.
 *
 */
#ifndef MEM_REPORT_H
#define MEM_REPORT_H

/** Comando `mem`: mapa físico de los 8 marcos de la RAM. (Integrante 2) */
void report_mem();

/** Comando `pagefaults`: historial de hits/fallos/reemplazos + resumen. (Integrante 3) */
void report_pagefaults();

#endif // MEM_REPORT_H