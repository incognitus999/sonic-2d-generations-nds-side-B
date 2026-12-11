// Prueba de NitroFS: archivos dentro de la propia ROM, leidos bajo demanda.
// Si esto funciona, el nivel se puede guardar en la ROM por tramos y cargar mientras se juega.
#include <nds.h>
#include <stdio.h>
#include <time.h>
#include <fat.h>
#include <filesystem.h>

static unsigned char buf[32768];

int main(int argc, char **argv) {
    consoleDemoInit();
    iprintf("Prueba de NitroFS\n\n");

    bool fat = fatInitDefault();          // necesario si se juega desde una flashcard
    iprintf("FAT: %s\n", fat ? "ok" : "no disponible");

    bool ok = false;
    // nitroFSInit recibe un char**: la ruta de la ROM tal como llega en argv (flashcard) o NULL (emulador / cartucho)
    if (argc > 0 && argv && argv[0]) ok = nitroFSInit(argv);
    if (!ok) ok = nitroFSInit(NULL);
    iprintf("NitroFS: %s\n\n", ok ? "OK" : "FALLO");

    if (ok) {
        FILE *f = fopen("nitro:/hola.txt", "r");
        if (f) {
            char line[64];
            if (fgets(line, sizeof(line), f)) iprintf("hola.txt: %s\n", line);
            fclose(f);
        } else iprintf("hola.txt: no se pudo abrir\n");

        FILE *g = fopen("nitro:/prueba4mb.bin", "rb");
        if (g) {
            time_t t0 = time(NULL);
            unsigned long total = 0, bad = 0;
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), g)) > 0) {
                for (size_t i = 0; i < n; i++)
                    if (buf[i] != (unsigned char)(((total + i) * 7 + 3) & 255)) bad++;
                total += n;
            }
            fclose(g);
            time_t t1 = time(NULL);
            iprintf("leido: %lu bytes\n", total);
            iprintf("errores de contenido: %lu\n", bad);
            iprintf("tiempo: %ld s\n", (long)(t1 - t0));
        } else iprintf("prueba4mb.bin: no se pudo abrir\n");
    }
    iprintf("\nListo.\n");
    while (1) swiWaitForVBlank();
    return 0;
}
