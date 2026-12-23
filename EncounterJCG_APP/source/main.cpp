// Contador Pokemon - app de historial de cazas (3DS homebrew, citro2d)
//
// Lee los dos archivos que escribe el plugin en la raiz de la SD:
//   historial_cazas.txt : fichas de las cazas finalizadas
//   cazas_pokemon.txt   : cazas activas
// Controles:
//   ARRIBA/ABAJO  elegir          IZQ/DER  saltar de 7 en 7
//   L / R         cambiar de lista (Historial / Activas)
//   Y             orden (reciente / A-Z)
//   A             cambiar de pagina en el detalle (resumen / shinies)
//   X             borrar la ficha elegida (solo Historial, con confirmacion)
//   START         salir
//
// Iconos opcionales: si existe sdmc:/pokemon_iconos/NNNN.t3x (NNNN = numero de Pokedex con
// 4 cifras, por ejemplo 0261.t3x) se muestra en el marco pequeno de la pantalla inferior.

#ifndef APP_TEST
#include <3ds.h>
#include <citro2d.h>
#include "fondo_sup_t3x.h"
#include "fondo_inf_t3x.h"
#include "ui_t3x.h"
#include "fuente_t3x.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#include "nombres.h"
#ifdef APP_TEST
#define KEY_L 1
#define KEY_R 2
#define KEY_START 4
#define KEY_X 8
#define KEY_Y 16
#define KEY_A 32
#define KEY_B 64
#endif

#ifndef RAIZ_SD
#define RAIZ_SD "sdmc:/"
#endif
static const char *RUTA_HISTORIAL     = RAIZ_SD "historial_cazas.txt";
static const char *RUTA_HISTORIAL_TMP = RAIZ_SD "historial_cazas.tmp";
static const char *RUTA_CAZAS         = RAIZ_SD "cazas_pokemon.txt";
static const char *RUTA_CAZAS_TMP     = RAIZ_SD "cazas_pokemon.tmp";

// ---------------------------------------------------------------------------
//  Datos
// ---------------------------------------------------------------------------
struct Fase
{
    int         especie    = 0;
    unsigned    encuentros = 0;
    std::string fecha;
    bool        esObjetivo = false;
};

// Una ficha del historial o una caza activa.
struct Entrada
{
    std::string       nombre;
    int               objetivo   = 0;   // numero de Pokedex; 0 = libre
    unsigned          encuentros = 0;
    std::string       inicio;           // "AAAA-MM-DD HH:MM"
    std::string       fin;              // solo en el historial
    std::vector<Fase> fases;
    std::string       raw;              // linea original, para reescribir sin perder nada
};

static std::vector<Entrada> g_historial;
static std::vector<Entrada> g_activas;
static int g_indiceActiva = 0;

// ---------------------------------------------------------------------------
//  Utilidades de texto y archivos
// ---------------------------------------------------------------------------
static std::vector<std::string> Dividir(const std::string &s, char sep)
{
    std::vector<std::string> r;
    size_t ini = 0;
    while (true)
    {
        size_t p = s.find(sep, ini);
        if (p == std::string::npos)
        {
            r.push_back(s.substr(ini));
            break;
        }
        r.push_back(s.substr(ini, p - ini));
        ini = p + 1;
    }
    return r;
}

static bool LeerArchivo(const char *ruta, std::string &salida)
{
    FILE *f = fopen(ruta, "rb");
    if (!f)
        return false;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0 || size > 262144)
    {
        fclose(f);
        return false;
    }
    salida.assign((size_t)size, '\0');
    size_t leido = fread(&salida[0], 1, (size_t)size, f);
    fclose(f);
    salida.resize(leido);
    return true;
}

// Escribe en un temporal y lo renombra, para no dejar el archivo a medias.
static bool EscribirSeguro(const char *ruta, const char *tmp, const std::string &texto)
{
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return false;
    size_t n = fwrite(texto.data(), 1, texto.size(), f);
    fclose(f);
    if (n != texto.size())
        return false;

    remove(ruta);
    return rename(tmp, ruta) == 0;
}

static void ParsearFases(const std::string &s, std::vector<Fase> &salida)
{
    if (s.empty())
        return;
    std::vector<std::string> items = Dividir(s, ';');
    for (size_t i = 0; i < items.size(); i++)
    {
        std::vector<std::string> p = Dividir(items[i], ',');
        if (p.size() < 4)
            continue;
        Fase f;
        f.especie    = atoi(p[0].c_str());
        f.encuentros = (unsigned)strtoul(p[1].c_str(), nullptr, 10);
        f.fecha      = p[2];
        f.esObjetivo = (p[3] == "1");
        salida.push_back(f);
    }
}

static int LimitarObjetivo(const std::string &s)
{
    int v = atoi(s.c_str());
    return (v >= 0 && v <= 721) ? v : 0;
}

// nombre|objetivo|encuentros|inicio|fin|fases
static bool ParsearFicha(const std::string &linea, Entrada &e)
{
    std::vector<std::string> p = Dividir(linea, '|');
    if (p.size() < 6)
        return false;
    e.nombre     = p[0];
    e.objetivo   = LimitarObjetivo(p[1]);
    e.encuentros = (unsigned)strtoul(p[2].c_str(), nullptr, 10);
    e.inicio     = p[3];
    e.fin        = p[4];
    ParsearFases(p[5], e.fases);
    e.raw        = linea;
    return true;
}

// cuenta|objetivo|inicio|nombre|fases   (o el formato antiguo: cuenta|nombre)
static bool ParsearCaza(const std::string &linea, Entrada &e)
{
    std::vector<std::string> p = Dividir(linea, '|');
    if (p.size() < 2)
        return false;
    e.encuentros = (unsigned)strtoul(p[0].c_str(), nullptr, 10);
    if (p.size() >= 5)
    {
        e.objetivo = LimitarObjetivo(p[1]);
        e.inicio   = p[2];
        e.nombre   = p[3];
        ParsearFases(p[4], e.fases);
    }
    else
        e.nombre = p[1];
    e.raw = linea;
    return true;
}

static std::vector<std::string> Lineas(const std::string &texto)
{
    std::vector<std::string> r;
    size_t pos = 0;
    while (pos < texto.size())
    {
        size_t fin = texto.find('\n', pos);
        if (fin == std::string::npos)
            fin = texto.size();
        std::string l = texto.substr(pos, fin - pos);
        pos = fin + 1;
        if (!l.empty() && l[l.size() - 1] == '\r')
            l.erase(l.size() - 1);
        if (!l.empty())
            r.push_back(l);
    }
    return r;
}

static void CargarTodo(void)
{
    g_historial.clear();
    g_activas.clear();
    g_indiceActiva = 0;

    std::string t;
    if (LeerArchivo(RUTA_HISTORIAL, t))
    {
        std::vector<std::string> ls = Lineas(t);
        for (size_t i = 0; i < ls.size(); i++)
        {
            Entrada e;
            if (ParsearFicha(ls[i], e))
                g_historial.push_back(e);
        }
    }

    t.clear();
    if (LeerArchivo(RUTA_CAZAS, t) || LeerArchivo(RUTA_CAZAS_TMP, t))
    {
        std::vector<std::string> ls = Lineas(t);
        for (size_t i = 0; i < ls.size(); i++)
        {
            if (ls[i].compare(0, 7, "ACTIVA=") == 0)
            {
                g_indiceActiva = atoi(ls[i].c_str() + 7);
                continue;
            }
            if (ls[i].compare(0, 4, "POS=") == 0 || ls[i].compare(0, 5, "AUTO=") == 0)
                continue;
            Entrada e;
            if (ParsearCaza(ls[i], e))
                g_activas.push_back(e);
        }
    }
    if (g_indiceActiva < 0 || g_indiceActiva >= (int)g_activas.size())
        g_indiceActiva = 0;
}

// Quita una ficha del historial y reescribe el archivo conservando las demas lineas tal cual.
static bool BorrarFicha(size_t idx)
{
    if (idx >= g_historial.size())
        return false;

    std::string t;
    for (size_t i = 0; i < g_historial.size(); i++)
    {
        if (i == idx)
            continue;
        t += g_historial[i].raw + "\n";
    }
    if (!EscribirSeguro(RUTA_HISTORIAL, RUTA_HISTORIAL_TMP, t))
        return false;

    g_historial.erase(g_historial.begin() + idx);
    return true;
}

// ---------------------------------------------------------------------------
//  Fechas (la fuente no tiene "/", asi que se usan guiones)
// ---------------------------------------------------------------------------
// Dias desde 1970-01-01 para una fecha civil (algoritmo estandar de calendario).
static long DiasDesdeCivil(int y, int m, int d)
{
    y -= (m <= 2);
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static bool MinutosDe(const std::string &fecha, long &minutos)
{
    int y, mo, d, h, mi;
    if (sscanf(fecha.c_str(), "%d-%d-%d %d:%d", &y, &mo, &d, &h, &mi) != 5)
        return false;
    minutos = (DiasDesdeCivil(y, mo, d) * 24 + h) * 60 + mi;
    return true;
}

static std::string Duracion(const std::string &inicio, const std::string &fin)
{
    long a, b;
    if (!MinutosDe(inicio, a) || !MinutosDe(fin, b) || b < a)
        return "-";
    long m = b - a;
    char buf[32];
    if (m >= 1440)
        snprintf(buf, sizeof(buf), "%dD %dH", (int)(m / 1440), (int)((m % 1440) / 60));
    else if (m >= 60)
        snprintf(buf, sizeof(buf), "%dH %dM", (int)(m / 60), (int)(m % 60));
    else
        snprintf(buf, sizeof(buf), "%dM", (int)m);
    return std::string(buf);
}

// "2026-11-17 16:52" -> "17-11-2026 16:52" (o, corta, "17-11-26")
static std::string FormatoFecha(const std::string &fecha, bool corta)
{
    int y, mo, d, h, mi;
    if (sscanf(fecha.c_str(), "%d-%d-%d %d:%d", &y, &mo, &d, &h, &mi) != 5)
        return "-";
    char buf[32];
    if (corta)
        snprintf(buf, sizeof(buf), "%02d-%02d-%02d", d, mo, y % 100);
    else
        snprintf(buf, sizeof(buf), "%02d-%02d-%04d %02d:%02d", d, mo, y, h, mi);
    return std::string(buf);
}

// ---------------------------------------------------------------------------
//  Dibujo: primitivas (en la consola usan citro2d; en las pruebas se graban)
// ---------------------------------------------------------------------------
typedef unsigned int Rgb;
#define RGB(r, g, b) (((unsigned)(r) << 16) | ((unsigned)(g) << 8) | (unsigned)(b))
static const Rgb COL_OSC   = RGB(23, 20, 43);    // tinta oscura de los marcos
static const Rgb COL_CREMA = RGB(243, 230, 168); // crema del interior de los marcos

enum Imagen
{
    IMG_FONDO_SUP, IMG_FONDO_INF,
    // el resto estan en la hoja "ui", en este mismo orden (el mismo que gfx/ui.t3s)
    IMG_MARCO_SUP, IMG_MARCO_GRANDE, IMG_MARCO_PEQ,
    IMG_L, IMG_L_HOLD, IMG_R, IMG_R_HOLD, IMG_START, IMG_START_HOLD,
    IMG_X, IMG_X_HOLD, IMG_Y, IMG_Y_HOLD, IMG_A, IMG_A_HOLD, IMG_B, IMG_B_HOLD,
    IMG_TOTAL
};

#ifdef APP_TEST

// ---- versiones de prueba: guardan las ordenes de dibujo ----

static std::vector<std::string> g_ordenes;
static bool g_hayIcono = false;

static void DibImagen(int img, int x, int y)
{
    char b[64]; snprintf(b, sizeof(b), "I %d %d %d", img, x, y); g_ordenes.push_back(b);
}
static void DibRect(int x, int y, int w, int h, Rgb c)
{
    char b[80]; snprintf(b, sizeof(b), "R %d %d %d %d %u", x, y, w, h, c); g_ordenes.push_back(b);
}
static void DibTexto(int x, int y, const std::string &t, Rgb c)
{
    char b[48]; snprintf(b, sizeof(b), "T %d %d %u ", x, y, c); g_ordenes.push_back(std::string(b) + t);
}
static void CargarIcono(int) {}
static bool DibIcono(int x, int y, int w, int h, int mov)
{
    if (!g_hayIcono) return false;
    char b[64]; snprintf(b, sizeof(b), "ICONO %d %d %d %d", x, y, w, h); g_ordenes.push_back(b); return true;
}
#else
// ---- versiones reales con citro2d ----
static C2D_SpriteSheet g_hojaFondoSup, g_hojaFondoInf, g_hojaUi, g_hojaFuente;
static C2D_Image       g_img[IMG_TOTAL];
static C3D_Tex        *g_texFuente = nullptr;
static Tex3DS_SubTexture g_glifos[95];
static const float PROFUNDIDAD = 0.5f; // misma profundidad para todo: manda el orden de dibujo

static C2D_Image g_icono;
static C2D_SpriteSheet g_hojaIcono = nullptr;
static int g_iconoNum = -1;

static u32 Color(Rgb c) { return C2D_Color32((c >> 16) & 255, (c >> 8) & 255, c & 255, 255); }

static void DibImagen(int img, int x, int y)
{
    C2D_DrawImageAt(g_img[img], (float)x, (float)y, PROFUNDIDAD, nullptr, 1.0f, 1.0f);
}
static void DibRect(int x, int y, int w, int h, Rgb c)
{
    C2D_DrawRectSolid((float)x, (float)y, PROFUNDIDAD, (float)w, (float)h, Color(c));
}
// Letras de 8x8 tomadas de una tira de imagen; se pintan del color pedido.
static void DibTexto(int x, int y, const std::string &t, Rgb c)
{
    C2D_ImageTint tinte;
    C2D_PlainImageTint(&tinte, Color(c), 1.0f);
    for (size_t i = 0; i < t.size(); i++)
    {
        unsigned char ch = (unsigned char)t[i];
        if (ch == ' ')
            continue;
        int idx = (ch >= 32 && ch <= 126) ? ch - 32 : '?' - 32;
        C2D_Image im = { g_texFuente, &g_glifos[idx] };
        C2D_DrawImageAt(im, (float)(x + 8 * (int)i), (float)y, PROFUNDIDAD, &tinte, 1.0f, 1.0f);
    }
}

// Carga el icono del Pokemon objetivo desde la SD, si existe.
static void CargarIcono(int num)
{
    if (num == g_iconoNum)
        return;
    g_iconoNum = num;
    if (g_hojaIcono)
    {
        C2D_SpriteSheetFree(g_hojaIcono);
        g_hojaIcono = nullptr;
    }
    if (num < 1 || num > 721)
        return;

    char ruta[64];
    snprintf(ruta, sizeof(ruta), "sdmc:/pokemon_iconos/%04d.t3x", num);
    g_hojaIcono = C2D_SpriteSheetLoad(ruta);
    if (g_hojaIcono && C2D_SpriteSheetCount(g_hojaIcono) > 0)
    {
        g_icono = C2D_SpriteSheetGetImage(g_hojaIcono, 0);
        C3D_TexSetFilter(g_icono.tex, GPU_NEAREST, GPU_NEAREST);
    }
    else if (g_hojaIcono)
    {
        C2D_SpriteSheetFree(g_hojaIcono);
        g_hojaIcono = nullptr;
    }
}

// Dibuja el icono centrado en el hueco (y lo reduce si no cabe). Devuelve false si no hay icono.
static bool DibIcono(int x, int y, int w, int h, int mov)
{
    if (!g_hojaIcono)
        return false;
   float iw = g_icono.subtex->width, ih = g_icono.subtex->height;
    float fit = (w / iw < h / ih) ? (w / iw) : (h / ih); // cuanto cabe en el hueco
    float esc = fit;                   // si no cabe, se reduce
    if (fit >= 2.0f)      esc = 2.0f;  // cabe el doble: pixeles limpios
    else if (fit >= 1.5f) esc = 1.5f;
    else if (fit >= 1.0f) esc = 1.0f;
    int dw = (int)(iw * esc), dh = (int)(ih * esc);
    int px = x + (w - dw) / 2;
    int py = y + (h - dh) / 2 + ((dh <= h - 2) ? mov : 0); // sin respirar si llena todo el hueco
    C2D_DrawImageAt(g_icono, (float)px, (float)py, PROFUNDIDAD, nullptr, esc, esc);
    return true;
}
#endif

// Triangulo de 4x7 (en la fuente, ">" es un corazon).
static void DibCursor(int x, int y, Rgb c)
{
    static const int ancho[7] = { 1, 2, 3, 4, 3, 2, 1 };
    for (int i = 0; i < 7; i++)
        DibRect(x, y + i, ancho[i], 1, c);
}

// ---------------------------------------------------------------------------
//  Estado de la interfaz
// ---------------------------------------------------------------------------
static const int FILAS = 7; // filas visibles en la lista y fases por pagina
static unsigned g_frame = 0; // sube 1 por cada vuelta del bucle (~60 por segundo)

// Desplazamiento vertical (0, 1 o 2 px). 'fase' desfasa el movimiento.
static int Respira(int fase)
{
    static const int ciclo[4] = { 0, 1, 2, 1 };
    return ciclo[((g_frame + fase) / 20) % 4];
}
static unsigned g_kHeld = 0; // teclas mantenidas en este frame

static bool Pulsado(unsigned tecla) { return (g_kHeld & tecla) != 0; }

// Dibuja un boton (la letra ya viene en la imagen). Si esta pulsado, usa la imagen "hold".
static void Boton(int x, int y, int img, int imgHold, bool pulsado)
{
    DibImagen(pulsado ? imgHold : img, x, y);
}
struct Estado
{
    int  pestana = 0;      // 0 = Historial, 1 = Activas
    int  orden = 0;        // 0 = reciente, 1 = A-Z
    int  pagina = 0;       // detalle: 0 = resumen, 1.. = paginas de shinies
    int  sel[2] = { 0, 0 };
    int  scroll[2] = { 0, 0 };
    bool confirmar = false;

};


static std::vector<int> g_vista[2]; // orden de las entradas, segun el criterio elegido

static const std::vector<Entrada> &Lista(int t) { return t == 0 ? g_historial : g_activas; }

static std::string Mayus(const std::string &s)
{
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] >= 'a' && r[i] <= 'z')
            r[i] = (char)(r[i] - 32);
    return r;
}

static void ReconstruirVistas(int orden)
{
    for (int t = 0; t < 2; t++)
    {
        const std::vector<Entrada> &l = Lista(t);
        std::vector<int> v(l.size());
        for (size_t i = 0; i < v.size(); i++)
            v[i] = (int)i;

        if (orden == 1)
        {
            std::sort(v.begin(), v.end(), [&l](int a, int b) {
                std::string na = Mayus(l[a].nombre), nb = Mayus(l[b].nombre);
                return na != nb ? na < nb : a < b;
            });
        }
        else if (t == 0)
        {
            // fichas: la ultima en terminar arriba (si empatan, la que esta mas abajo en el archivo)
            std::sort(v.begin(), v.end(), [&l](int a, int b) {
                return l[a].fin != l[b].fin ? l[a].fin > l[b].fin : a > b;
            });
        }
        else
        {
            // activas: la que usa el plugin primero, luego por fecha de inicio
            std::sort(v.begin(), v.end(), [&l](int a, int b) {
                bool aa = (a == g_indiceActiva), ab = (b == g_indiceActiva);
                if (aa != ab) return aa;
                return l[a].inicio != l[b].inicio ? l[a].inicio > l[b].inicio : a > b;
            });
        }
        g_vista[t] = v;
    }
}

static int PosicionDe(int t, int original)
{
    const std::vector<int> &v = g_vista[t];
    for (size_t i = 0; i < v.size(); i++)
        if (v[i] == original)
            return (int)i;
    return 0;
}

static void Ajustar(Estado &e)
{
    for (int t = 0; t < 2; t++)
    {
        int n = (int)g_vista[t].size();
        if (e.sel[t] >= n) e.sel[t] = n - 1;
        if (e.sel[t] < 0)  e.sel[t] = 0;
        if (e.sel[t] < e.scroll[t]) e.scroll[t] = e.sel[t];
        if (e.sel[t] >= e.scroll[t] + FILAS) e.scroll[t] = e.sel[t] - FILAS + 1;
        int maxScroll = (n > FILAS) ? n - FILAS : 0;
        if (e.scroll[t] > maxScroll) e.scroll[t] = maxScroll;
        if (e.scroll[t] < 0) e.scroll[t] = 0;
    }
}

static const Entrada *Seleccionada(const Estado &e)
{
    const std::vector<int> &v = g_vista[e.pestana];
    if (v.empty())
        return nullptr;
    return &Lista(e.pestana)[v[e.sel[e.pestana]]];
}

static int IndiceOriginal(const Estado &e)
{
    const std::vector<int> &v = g_vista[e.pestana];
    return v.empty() ? -1 : v[e.sel[e.pestana]];
}

static int PaginasShinies(const Entrada &en)
{
    int p = ((int)en.fases.size() + FILAS - 1) / FILAS;
    return p < 1 ? 1 : p;
}

static void MoverSel(Estado &e, int delta)
{
    if (g_vista[e.pestana].empty()) return;
    e.sel[e.pestana] += delta;
    e.pagina = 0;
    Ajustar(e);
}

static void CambiarPestana(Estado &e)
{
    e.pestana = 1 - e.pestana;
    e.pagina = 0;
    e.confirmar = false;
    if (e.pestana == 1 && !g_activas.empty())
        e.sel[1] = PosicionDe(1, g_indiceActiva); // empieza sobre la caza en uso
    Ajustar(e);
}

static void CambiarOrden(Estado &e)
{
    int original[2] = { 0, 0 };
    for (int t = 0; t < 2; t++)
        original[t] = g_vista[t].empty() ? 0 : g_vista[t][e.sel[t]];
    e.orden = 1 - e.orden;
    ReconstruirVistas(e.orden);
    for (int t = 0; t < 2; t++)
        e.sel[t] = PosicionDe(t, original[t]);
    e.pagina = 0;
    Ajustar(e);
}

static void SiguientePagina(Estado &e)
{
    const Entrada *en = Seleccionada(e);
    if (!en) return;
    e.pagina = (e.pagina + 1) % (PaginasShinies(*en) + 1);
}

static bool BorrarSeleccion(Estado &e)
{
    e.confirmar = false;
    if (e.pestana != 0) return false;
    int idx = IndiceOriginal(e);
    if (idx < 0 || !BorrarFicha((size_t)idx)) return false;
    ReconstruirVistas(e.orden);
    e.pagina = 0;
    Ajustar(e);
    return true;
}

// ---------------------------------------------------------------------------
//  Textos de las pantallas
// ---------------------------------------------------------------------------
static const Fase *FaseObjetivo(const Entrada &e)
{
    const Fase *r = nullptr;
    for (size_t i = 0; i < e.fases.size(); i++)
        if (e.fases[i].esObjetivo)
            r = &e.fases[i];
    return r;
}

static std::string TextoFila(const Entrada &e, bool marcaActiva)
{
    char b[96];
    std::string nm = (marcaActiva ? "*" : "") + e.nombre;
    snprintf(b, sizeof(b), "%-18.18s %-11.11s %6u", nm.c_str(),
             e.objetivo ? NombrePokemon(e.objetivo) : "libre", e.encuentros);
    return std::string(b);
}

struct Linea { std::string texto; bool resaltada; };

static std::vector<Linea> LineasResumen(const Entrada &e, bool historial, bool enUso)
{
    std::vector<Linea> l;
    char b[96];

    l.push_back({ e.nombre, false });
    if (e.objetivo)
        snprintf(b, sizeof(b), "OBJETIVO: %d %s", e.objetivo, NombrePokemon(e.objetivo));
    else
        snprintf(b, sizeof(b), "OBJETIVO: LIBRE");
    l.push_back({ b, false });

    if (e.objetivo)
    {
        const Fase *f = FaseObjetivo(e);
        if (f)
        {
            snprintf(b, sizeof(b), "CONSEGUIDO A LOS %u ENC.", f->encuentros);
            l.push_back({ b, true });
        }
        else if (historial)
            l.push_back({ "SIN SHINY OBJETIVO ANOTADO", false });
    }

    snprintf(b, sizeof(b), "ENCUENTROS: %u", e.encuentros);
    l.push_back({ b, false });
    l.push_back({ "INICIO: " + FormatoFecha(e.inicio, false), false });
    if (historial)
    {
        l.push_back({ "FIN:    " + FormatoFecha(e.fin, false), false });
        l.push_back({ "DURACION: " + Duracion(e.inicio, e.fin), false });
    }
    else
        l.push_back({ enUso ? "EN USO EN EL PLUGIN" : "CAZA GUARDADA", false });

    snprintf(b, sizeof(b), "SHINIES: %u     A: VER", (unsigned)e.fases.size());
    l.push_back({ b, false });
    return l;
}

static std::string TextoFase(int n, const Fase &f)
{
    char b[96];
    snprintf(b, sizeof(b), "%d %-11.11s %5u %s", n, NombrePokemon(f.especie), f.encuentros,
             FormatoFecha(f.fecha, true).c_str());
    return std::string(b);
}

// ---------------------------------------------------------------------------
//  Pantallas
// ---------------------------------------------------------------------------
static void TextoCentrado(int x, int ancho, int y, const std::string &t, Rgb c)
{
    DibTexto(x + (ancho - 8 * (int)t.size()) / 2, y, t, c);
}

// Pestana con fondo oscuro si esta activa.
static void Pestana(int x, int y, const char *nombre, bool activa)
{
    int n = (int)strlen(nombre);
    if (activa)
    {
        DibRect(x - 3, y - 1, n * 8 + 6, 10, COL_OSC);
        DibTexto(x, y, nombre, COL_CREMA);
    }
    else
        DibTexto(x, y, nombre, COL_OSC);
}

static void PantallaSuperior(const Estado &e)
{
    // piezas fijas, de atras hacia delante
    DibImagen(IMG_FONDO_SUP, 0, 0);
    DibImagen(IMG_MARCO_SUP, 6, 6);

    // L y R (50x52)
    Boton(89,  159, IMG_L, IMG_L_HOLD, Pulsado(KEY_L));
    Boton(259, 159, IMG_R, IMG_R_HOLD, Pulsado(KEY_R));

    // START (73x57)
    Boton(162, 154, IMG_START, IMG_START_HOLD, Pulsado(KEY_START));

    // Cuatro botones pequenos (26x26), de izquierda a derecha: B, X, Y, A
    Boton(140, 197, IMG_B, IMG_B_HOLD, Pulsado(KEY_B));
    Boton(168, 212, IMG_X, IMG_X_HOLD, Pulsado(KEY_X));
    Boton(205, 212, IMG_Y, IMG_Y_HOLD, Pulsado(KEY_Y));
    Boton(233, 197, IMG_A, IMG_A_HOLD, Pulsado(KEY_A));

    // zona de texto: el hueco crema del marco va de x 37 a 362 y de y 26 a 134.
    // Se deja 3 px de margen: x 40..358 (319 px = 39 letras).
    const int X0 = 40, W = 319;
    const int YP = 30;          // y de las pestanas
    const int YL = 43;          // y de la primera fila
    const int PASO = 11;        // alto de cada fila
    const int t = e.pestana;
    const std::vector<Entrada> &lista = Lista(t);
    const std::vector<int> &vista = g_vista[t];
    int total = (int)vista.size();

    Pestana(44, YP, "HISTORIAL", t == 0);
    Pestana(132, YP, "ACTIVAS", t == 1);
    if (total > 0)
    {
        char pos[32];
        snprintf(pos, sizeof(pos), "%d DE %d", e.sel[t] + 1, total);
        DibTexto(X0 + W - 1 - 8 * (int)strlen(pos), YP, pos, COL_OSC);
    }
    DibRect(X0, YP + 10, W, 1, COL_OSC);

    if (total == 0)
    {
        if (t == 0)
        {
            DibTexto(44, 56, "TODAVIA NO HAY FICHAS.", COL_OSC);
            DibTexto(44, 72, "FINALIZA UNA CAZA DESDE EL", COL_OSC);
            DibTexto(44, 82, "MENU DEL PLUGIN (SELECT):", COL_OSC);
            DibTexto(44, 92, "CAZAS, FINALIZAR CAZA.", COL_OSC);
        }
        else
            DibTexto(44, 56, "NO HAY CAZAS ACTIVAS.", COL_OSC);
    }

    int y = YL;
    for (int i = e.scroll[t]; i < total && i < e.scroll[t] + FILAS; i++)
    {
        const Entrada &en = lista[vista[i]];
        std::string fila = TextoFila(en, t == 1 && vista[i] == g_indiceActiva);
        if (i == e.sel[t])
        {
            DibRect(X0, y - 1, W - 7, PASO - 1, COL_OSC);
            DibCursor(X0 + 2, y + 1, COL_CREMA);
            DibTexto(X0 + 9, y, fila, COL_CREMA);
        }
        else
            DibTexto(X0 + 9, y, fila, COL_OSC);
        y += PASO;
    }

    // barra de desplazamiento
    const int bx = X0 + W - 4, by = YL - 1, bh = FILAS * PASO;
    DibRect(bx, by, 4, bh, COL_OSC);
    DibRect(bx + 1, by + 1, 2, bh - 2, COL_CREMA);
    if (total > 0)
    {
        int pista = bh - 2;
        int alto = (total <= FILAS) ? pista : (pista * FILAS) / total;
        if (alto < 6) alto = 6;
        int recorrido = pista - alto;
        int desp = (total > FILAS) ? (recorrido * e.scroll[t]) / (total - FILAS) : 0;
        DibRect(bx + 1, by + 1 + desp, 2, alto, COL_OSC);
    }
    DibRect(X0, by + bh + 1, W, 1, COL_OSC);

    // pie
    char pie[64];
    const char *ord = e.orden == 0 ? "RECIENTE" : "A-Z";
    if (t == 0)
    {
        unsigned suma = 0;
        for (size_t i = 0; i < g_historial.size(); i++) suma += g_historial[i].encuentros;
        snprintf(pie, sizeof(pie), "FICHAS %u  ENC %u  Y:%s", (unsigned)g_historial.size(), suma, ord);
    }
    else
        snprintf(pie, sizeof(pie), "CAZAS %u  Y:%s  *:EN USO", (unsigned)g_activas.size(), ord);
    DibTexto(44, by + bh + 4, pie, COL_OSC);

    // confirmacion de borrado, encima de la lista (centrada en el hueco)
    if (e.confirmar)
    {
        DibRect(77, 58, 246, 44, COL_OSC);
        TextoCentrado(77, 246, 66, "BORRAR ESTA FICHA?", COL_CREMA);
        TextoCentrado(77, 246, 82, "A: SI     B: NO", COL_CREMA);
    }
}

static void PantallaInferior(const Estado &e)
{
    DibImagen(IMG_FONDO_INF, 0, 0);
    DibImagen(IMG_MARCO_GRANDE, 15, 15);
    DibImagen(IMG_MARCO_PEQ, 106, 163);

    // hueco del marco grande: x 39..280, y 33..134
    const int X0 = 39, Y0 = 33, X1 = 280, Y1 = 135, TX = 44;
    const Entrada *en = Seleccionada(e);

    if (!en)
    {
        TextoCentrado(X0, X1 - X0, Y0 + 40, "SIN DATOS QUE MOSTRAR", COL_OSC);
        TextoCentrado(115, 87, 192, "SIN IMAGEN", COL_OSC);
        return;
    }

    bool historial = (e.pestana == 0);
    bool enUso = (!historial && IndiceOriginal(e) == g_indiceActiva);
    int paginas = PaginasShinies(*en);

    Pestana(TX, Y0 + 3, "RESUMEN", e.pagina == 0);
    Pestana(TX + 72, Y0 + 3, "SHINIES", e.pagina > 0);
    if (e.pagina > 0 && paginas > 1)
    {
        char p[32];
        snprintf(p, sizeof(p), "%d DE %d", e.pagina, paginas);
        DibTexto(X1 - 8 - 8 * (int)strlen(p), Y0 + 3, p, COL_OSC);
    }
    DibRect(X0 + 4, Y0 + 14, X1 - X0 - 7, 1, COL_OSC);

    int y = Y0 + 19;
    if (e.pagina == 0)
    {
        std::vector<Linea> ls = LineasResumen(*en, historial, enUso);
        for (size_t i = 0; i < ls.size(); i++)
        {
            if (ls[i].resaltada)
            {
                DibRect(TX - 3, y - 2, 8 * (int)ls[i].texto.size() + 6, 12, COL_OSC);
                DibTexto(TX, y, ls[i].texto, COL_CREMA);
            }
            else
                DibTexto(TX, y, ls[i].texto, COL_OSC);
            y += 10;
        }
    }
    else
    {
        int desde = (e.pagina - 1) * FILAS;
        bool hayObj = false;
        if (en->fases.empty())
            DibTexto(TX, y, "TODAVIA NO HAY SHINIES", COL_OSC);
        for (int i = desde; i < (int)en->fases.size() && i < desde + FILAS; i++)
        {
            const Fase &f = en->fases[i];
            std::string t = TextoFase(i + 1, f);
            if (f.esObjetivo)
            {
                hayObj = true;
                DibRect(TX - 3, y - 2, 8 * (int)t.size() + 6, 12, COL_OSC);
                DibTexto(TX, y, t, COL_CREMA);
            }
            else
                DibTexto(TX, y, t, COL_OSC);
            y += 10;
        }
        std::string pie = hayObj ? "BARRA:OBJETIVO  " : "";
        pie += (e.pagina == paginas) ? "A:RESUMEN" : "A:SIGUIENTE";
        DibTexto(TX, Y1 - 12, pie, COL_OSC);
    }

    // marco pequeno (hueco x 115..201, y 172..220): icono del Pokemon objetivo, o un aviso
    CargarIcono(en->objetivo);
    if (!DibIcono(115, 172, 87, 49, Respira(45) - 1))
    {
        TextoCentrado(115, 87, 187, en->objetivo ? "SIN IMAGEN" : "CAZA LIBRE", COL_OSC);
        if (en->objetivo)
        {
            char n[32];
            snprintf(n, sizeof(n), "NO.%d", en->objetivo);
            TextoCentrado(115, 87, 201, n, COL_OSC);
        }
    }
}

// ---------------------------------------------------------------------------
//  Programa principal (solo en la consola)
// ---------------------------------------------------------------------------
#ifndef APP_TEST

static bool IniciarGraficos(void)
{
    g_hojaFondoSup = C2D_SpriteSheetLoadFromMem(fondo_sup_t3x, fondo_sup_t3x_size);
    g_hojaFondoInf = C2D_SpriteSheetLoadFromMem(fondo_inf_t3x, fondo_inf_t3x_size);
    g_hojaUi       = C2D_SpriteSheetLoadFromMem(ui_t3x, ui_t3x_size);
    g_hojaFuente   = C2D_SpriteSheetLoadFromMem(fuente_t3x, fuente_t3x_size);
    if (!g_hojaFondoSup || !g_hojaFondoInf || !g_hojaUi || !g_hojaFuente)
        return false;

    g_img[IMG_FONDO_SUP] = C2D_SpriteSheetGetImage(g_hojaFondoSup, 0);
    g_img[IMG_FONDO_INF] = C2D_SpriteSheetGetImage(g_hojaFondoInf, 0);
    for (int i = IMG_MARCO_SUP; i < IMG_TOTAL; i++)
        g_img[i] = C2D_SpriteSheetGetImage(g_hojaUi, (size_t)(i - IMG_MARCO_SUP));

    // la tira de letras (95 glifos de 8x8): se recorta una por una
    C2D_Image tira = C2D_SpriteSheetGetImage(g_hojaFuente, 0);
    g_texFuente = tira.tex;
    const Tex3DS_SubTexture *st = tira.subtex;
    for (int i = 0; i < 95; i++)
    {
        g_glifos[i] = *st;
        g_glifos[i].width  = 8;
        g_glifos[i].height = 8;
        g_glifos[i].left   = st->left + (st->right - st->left) * ((float)(i * 8) / 760.0f);
        g_glifos[i].right  = st->left + (st->right - st->left) * ((float)((i + 1) * 8) / 760.0f);
    }

    // pixel art: sin suavizado
    C3D_TexSetFilter(g_texFuente, GPU_NEAREST, GPU_NEAREST);
    for (int i = 0; i < IMG_TOTAL; i++)
        C3D_TexSetFilter(g_img[i].tex, GPU_NEAREST, GPU_NEAREST);
    return true;
}
static u8 *g_audio = nullptr;
static ndspWaveBuf g_onda;
static bool g_audioOk = false;

static void IniciarMusica(const char *ruta)
{
    if (R_FAILED(ndspInit()))
        return; // sin dspfirm.cdc la app sigue, pero sin musica

    FILE *f = fopen(ruta, "rb");
    if (!f) { ndspExit(); return; }

    u8 cab[12];
    if (fread(cab, 1, 12, f) != 12 || memcmp(cab, "RIFF", 4) != 0 || memcmp(cab + 8, "WAVE", 4) != 0)
    { fclose(f); ndspExit(); return; }

    // Recorre los bloques del WAV hasta encontrar "fmt " y "data" (se salta metadatos).
    u16 canales = 0, bits = 0, formato = 0;
    u32 hz = 0, datosLen = 0;
    bool hayData = false;
    u8 ch[8];
    while (fread(ch, 1, 8, f) == 8)
    {
        u32 tam = ch[4] | (ch[5] << 8) | (ch[6] << 16) | ((u32)ch[7] << 24);
        if (memcmp(ch, "fmt ", 4) == 0 && tam >= 16)
        {
            u8 fm[16];
            if (fread(fm, 1, 16, f) != 16) break;
            formato = fm[0] | (fm[1] << 8);
            canales = fm[2] | (fm[3] << 8);
            hz      = fm[4] | (fm[5] << 8) | (fm[6] << 16) | ((u32)fm[7] << 24);
            bits    = fm[14] | (fm[15] << 8);
            fseek(f, (long)(tam - 16 + (tam & 1)), SEEK_CUR);
        }
        else if (memcmp(ch, "data", 4) == 0)
        {
            datosLen = tam;
            hayData = true;
            break; // el archivo queda justo al inicio de los datos
        }
        else
            fseek(f, (long)(tam + (tam & 1)), SEEK_CUR);
    }

    if (!hayData || formato != 1 || bits != 16 || canales < 1 || canales > 2
        || datosLen == 0 || datosLen > 8 * 1024 * 1024)
    { fclose(f); ndspExit(); return; }

    g_audio = (u8 *)linearAlloc(datosLen);
    if (!g_audio) { fclose(f); ndspExit(); return; }
    size_t leido = fread(g_audio, 1, datosLen, f);
    fclose(f);
    DSP_FlushDataCache(g_audio, leido);

    ndspSetOutputMode(canales == 2 ? NDSP_OUTPUT_STEREO : NDSP_OUTPUT_MONO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, (float)hz);
    ndspChnSetFormat(0, canales == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    float mezcla[12] = { 0 };
    mezcla[0] = mezcla[1] = 0.5f; // volumen
    ndspChnSetMix(0, mezcla);

    memset(&g_onda, 0, sizeof(g_onda));
    g_onda.data_vaddr = g_audio;
    g_onda.nsamples   = (u32)(leido / (2 * canales));
    g_onda.looping    = true;
    ndspChnWaveBufAdd(0, &g_onda);
    g_audioOk = true;
}

static void PararMusica(void)
{
    if (!g_audioOk) return;
    ndspChnWaveBufClear(0);
    ndspExit();
    linearFree(g_audio);
    g_audio = nullptr;
    g_audioOk = false;
}
int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    C3D_RenderTarget *sup = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget *inf = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    bool graficosOk = IniciarGraficos();
    IniciarMusica("sdmc:/musica.wav");

    CargarTodo();
    Estado e;
    ReconstruirVistas(e.orden);
    Ajustar(e);

    int retenido = 0; // para repetir ARRIBA/ABAJO manteniendo pulsado

    while (aptMainLoop())
    {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();
        g_frame++;
       g_kHeld = kHeld;
        if (kDown & KEY_START)
            break;

        if (e.confirmar)
        {
            if (kDown & KEY_A)
                BorrarSeleccion(e);
            else if (kDown & KEY_B)
                e.confirmar = false;
        }
        else
        {
            if (kDown & (KEY_L | KEY_R))
                CambiarPestana(e);

            int paso = 0;
            if (kDown & KEY_DOWN)
                paso = 1;
            else if (kDown & KEY_UP)
                paso = -1;
            else if (kHeld & (KEY_DOWN | KEY_UP))
            {
                if (++retenido > 20 && (retenido % 3) == 0)
                    paso = (kHeld & KEY_DOWN) ? 1 : -1;
            }
            else
                retenido = 0;
            if (paso != 0)
                MoverSel(e, paso);

            if (kDown & KEY_RIGHT) MoverSel(e, FILAS);
            if (kDown & KEY_LEFT)  MoverSel(e, -FILAS);
            if (kDown & KEY_Y)     CambiarOrden(e);
            if (kDown & KEY_A)     SiguientePagina(e);
            if ((kDown & KEY_X) && e.pestana == 0 && Seleccionada(e))
                e.confirmar = true;
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        if (graficosOk)
        {
            C2D_TargetClear(sup, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(sup);
            PantallaSuperior(e);
            

            C2D_TargetClear(inf, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(inf);
            PantallaInferior(e);
        }
        else
        {
            // no se pudieron cargar los graficos: pantalla roja
            C2D_TargetClear(sup, C2D_Color32(160, 0, 0, 255));
            C2D_TargetClear(inf, C2D_Color32(160, 0, 0, 255));
        }
        C3D_FrameEnd(0);
    }
    PararMusica();
    if (g_hojaIcono)    C2D_SpriteSheetFree(g_hojaIcono);
    if (g_hojaFuente)   C2D_SpriteSheetFree(g_hojaFuente);
    if (g_hojaUi)       C2D_SpriteSheetFree(g_hojaUi);
    if (g_hojaFondoInf) C2D_SpriteSheetFree(g_hojaFondoInf);
    if (g_hojaFondoSup) C2D_SpriteSheetFree(g_hojaFondoSup);

    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}

#endif // APP_TEST
