; ext_init.s -- wird vom Startcode vor stock_main aufgerufen (ungenutzter Hook des Originals).
; Belegt die Variablen aus src/*.c mit ihren Anfangswerten; benutzt dafuer die
; Initialisierungsroutine des Originals mit der vom Linker erzeugten Tabelle .dinit.
; Ohne eigene Variablen gibt es keine Tabelle, der Linker setzt ihre Adresse dann auf 0. Dort liegt
; der Bootloader: ohne die Abfrage wuerde sein Code als Tabelle gelesen und wahllos RAM beschrieben.
        .text
        .global _ext_init
_ext_init:
        mov     #__dinit_tbloffset, w0
        mov     #__dinit_tblpage, w1
        ior     w0, w1, w2
        bra     z, 1f
        goto    _fn_005132
1:      return
        .end
