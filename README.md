# Sonic Generations 2D (DS) - Acto 2, nivel completo por tramos

Un solo juego: sonic2d.nds (ARM7 "maine"; si hiciera falta: make ARM7NAME=ragdoll)

El nivel (44 200 px) vive en nitrofiles/ (dentro de la ROM): 18 tramos que se solapan,
cada uno en 3 zooms, mas su colision (terreno, plataformas y rieles).

Controles
- Cruz: mover. Arriba / Abajo quieto: mirar arriba / agacharse (la camara se desplaza)
- A / X: saltar. A otra vez en el aire: homing attack (si hay enemigo cerca) o impulso aereo
- B / Y (mantener): boost (con aura)
- Abajo en el aire: stomp. Abajo corriendo: deslizarse (necesario para pasar bajo techos bajos)
- R / L: light speed dash (salta de anillo en anillo si hay anillos cerca)
- SELECT: cambiar zoom (100% -> 75% -> 50%)
- START: (prueba) salta adelante: al siguiente anillo lejano, punto de control o la meta
- Rieles: al caer sobre uno, Sonic se desliza por el (A para saltar)
- Paredes y curvas: a mas de ~5 px/cuadro Sonic sube por ellas

Si Sonic cae al vacio o muere, reaparece en el ultimo punto de control o en suelo firme reciente.
Si el juego se cuelga, la pantalla de abajo muestra "COLGADO en: ..." con el paso donde se detuvo.
