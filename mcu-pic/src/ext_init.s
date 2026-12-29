; ext_init.s -- wird vom Startcode vor stock_main aufgerufen (ungenutzter Hook des Originals).
; Belegt die Variablen aus src/*.c mit ihren Anfangswerten; benutzt dafuer die
; Initialisierungsroutine des Originals mit der vom Linker erzeugten Tabelle .dinit.
        .text
        .global _ext_init
_ext_init:
        mov     #__dinit_tbloffset, w0
        mov     #__dinit_tblpage, w1
        goto    _fn_005132
        .end
