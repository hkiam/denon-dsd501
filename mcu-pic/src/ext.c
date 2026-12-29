/*
 * ext.c -- Platz fuer eigene Erweiterungen.
 *
 * Hier (und in weiteren eigenen .c-Dateien in src/) sind normale globale und statische
 * Variablen mit Anfangswerten erlaubt sowie eigene Texte ueber TXT("...").
 *   RAM    512 Bytes (EXT_RAM in tools/decomp/stocklib.py)
 *   Texte  rund 570 Bytes (Ende der PSV-Seite 1)
 *   Code   mehrere tausend Worte
 * Der Build bricht ab, wenn einer der Bereiche ueberlaeuft.
 */
#include "fw.h"
