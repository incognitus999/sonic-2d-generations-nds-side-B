# Sonic Generations 2D (DS) - Acto 2, nivel completo por tramos

Un solo juego: sonic2d.nds (ARM7 "maine"; si hiciera falta: make ARM7NAME=ragdoll)

El nivel (44 200 px) vive en nitrofiles/ (dentro de la ROM): 18 tramos que se solapan,
cada uno en 3 zooms, mas su colision. El juego carga el siguiente cuando Sonic se acerca
y cambia durante el VBlank sin que se note.

Controles
- Cruz: mover. Arriba / Abajo quieto: mirar arriba / agacharse (la camara se desplaza)
- A / X: saltar. A otra vez en el aire: homing attack (si hay enemigo cerca) o impulso aereo
- B / Y (mantener): boost (con aura)
- Abajo en el aire: stomp. Abajo corriendo: deslizarse
- R / L: light speed dash (salta de anillo en anillo si hay anillos cerca)
- SELECT: cambiar zoom (100% -> 75% -> 50%)
- START: (prueba) salta unos 1800 px hacia delante, al siguiente anillo

Si Sonic cae al vacio o muere, reaparece unos segundos antes, en suelo firme.
