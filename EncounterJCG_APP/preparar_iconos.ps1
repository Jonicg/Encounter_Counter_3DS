# preparar_iconos.ps1
# Convierte la carpeta de iconos shiny (nombres tipo "bulbasaur.png") en los archivos que lee la app:
#   0001.t3x, 0002.t3x ... 0721.t3x   (numero de Pokedex nacional con 4 cifras)
#
# Que hace con cada icono:
#   1) Averigua su numero de Pokedex usando la tabla de nombres.h (la misma que usa la app).
#   2) Recorta los bordes transparentes (asi el Pokemon ocupa todo el marco pequeno).
#   3) Lo guarda como 0001.png, etc., y llama a tex3ds para crear el .t3x.
#
# USO (desde PowerShell, en la carpeta del proyecto):
#   powershell -ExecutionPolicy Bypass -File .\preparar_iconos.ps1 -Origen "C:\ruta\a\la\carpeta\shiny"
#
# Parametros opcionales:
#   -Nombres  ruta a nombres.h   (por defecto .\source\nombres.h)
#   -Salida   carpeta de salida  (por defecto .\iconos_listos)
#
# Resultado: la carpeta  iconos_listos\pokemon_iconos  se copia entera a la SD como  sd:/pokemon_iconos/

param(
    [Parameter(Mandatory = $true)][string]$Origen,
    [string]$Nombres = ".\source\nombres.h",
    [string]$Salida  = ".\iconos_listos"
)

# Hueco del marco pequeno de la pantalla inferior (mismo que DibIcono en main.cpp)
$HUECO_W = 87
$HUECO_H = 49

# Rutas completas (.NET no usa la carpeta actual de PowerShell)
$ps      = $ExecutionContext.SessionState.Path
$Origen  = $ps.GetUnresolvedProviderPathFromPSPath($Origen)
$Nombres = $ps.GetUnresolvedProviderPathFromPSPath($Nombres)
$Salida  = $ps.GetUnresolvedProviderPathFromPSPath($Salida)

if (-not (Test-Path -LiteralPath $Origen))  { Write-Host "No existe la carpeta de iconos: $Origen" -ForegroundColor Red; exit 1 }
if (-not (Test-Path -LiteralPath $Nombres)) { Write-Host "No encuentro nombres.h en: $Nombres (usa -Nombres)" -ForegroundColor Red; exit 1 }

# Recorte de bordes transparentes, en C# para que sea rapido
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;

public static class Recorte
{
    // Devuelve "ANCHOxALTO" del resultado, o "vacio" si la imagen es totalmente transparente.
    public static string Guardar(string origen, string destino)
    {
        using (Bitmap src = new Bitmap(origen))
        {
            int w = src.Width, h = src.Height;
            int x0 = w, y0 = h, x1 = -1, y1 = -1;
            for (int y = 0; y < h; y++)
            {
                for (int x = 0; x < w; x++)
                {
                    if (src.GetPixel(x, y).A > 0)
                    {
                        if (x < x0) x0 = x;
                        if (x > x1) x1 = x;
                        if (y < y0) y0 = y;
                        if (y > y1) y1 = y;
                    }
                }
            }
            if (x1 < 0) return "vacio";

            int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
            using (Bitmap dst = new Bitmap(cw, ch, PixelFormat.Format32bppArgb))
            {
                for (int y = 0; y < ch; y++)
                    for (int x = 0; x < cw; x++)
                        dst.SetPixel(x, y, src.GetPixel(x0 + x, y0 + y));
                dst.Save(destino, ImageFormat.Png);
            }
            return cw + "x" + ch;
        }
    }
}
"@

# Nombres (indice 0 = "---", 1..721 = Pokemon) leidos de nombres.h
$txt = Get-Content -Raw -LiteralPath $Nombres
$ini = $txt.IndexOf("NOMBRES_POKEMON[722]")
if ($ini -lt 0) { Write-Host "nombres.h no tiene la tabla NOMBRES_POKEMON." -ForegroundColor Red; exit 1 }
$fin   = $txt.IndexOf("};", $ini)
$lista = @([regex]::Matches($txt.Substring($ini, $fin - $ini), '"([^"]*)"') | ForEach-Object { $_.Groups[1].Value })
if ($lista.Count -lt 722) { Write-Host "La tabla de nombres tiene $($lista.Count) entradas (se esperaban 722)." -ForegroundColor Red; exit 1 }

# Iconos de la carpeta (solo el nivel superior, sin subcarpetas)
$archivos = @{}
Get-ChildItem -LiteralPath $Origen -File -Filter *.png | ForEach-Object { $archivos[$_.BaseName.ToLower()] = $_.FullName }
$claves = @($archivos.Keys | Sort-Object)
Write-Host "Iconos encontrados en la carpeta: $($claves.Count)"

$dirPng = Join-Path $Salida "png"
$dirT3x = Join-Path $Salida "pokemon_iconos"
New-Item -ItemType Directory -Force -Path $dirPng, $dirT3x | Out-Null

$tex = Get-Command tex3ds -ErrorAction SilentlyContinue
if (-not $tex) { Write-Host "AVISO: no encuentro tex3ds. Solo se crean los PNG recortados." -ForegroundColor Yellow }

$faltan  = @()
$grandes = @()
$formas  = @()
$hechos  = 0

for ($n = 1; $n -le 721; $n++) {
    $nombre = $lista[$n]
    $slug   = (($nombre.ToLower() -replace "[.']", "") -replace " ", "-")
    $num    = "{0:0000}" -f $n

    $fuente = $null
    if ($archivos.ContainsKey($slug)) {
        $fuente = $archivos[$slug]
    } else {
        # Si no hay icono con el nombre exacto, se usa la primera forma (ej. "deoxys-normal")
        $cand = $claves | Where-Object { $_.StartsWith($slug + "-") } | Select-Object -First 1
        if ($cand) { $fuente = $archivos[$cand]; $formas += "$num $nombre -> $cand" }
    }
    if (-not $fuente) { $faltan += "$num $nombre"; continue }

    $png = Join-Path $dirPng "$num.png"
    $dim = [Recorte]::Guardar($fuente, $png)
    if ($dim -eq "vacio") { $faltan += "$num $nombre (imagen vacia)"; continue }

    $p = $dim.Split('x')
    if ([int]$p[0] -gt $HUECO_W -or [int]$p[1] -gt $HUECO_H) { $grandes += "$num $nombre $dim" }

    if ($tex) {
        $t3x = Join-Path $dirT3x "$num.t3x"
        & tex3ds -f rgba -z auto -o $t3x $png | Out-Null
        if ($LASTEXITCODE -ne 0) { Write-Host "tex3ds fallo en $num" -ForegroundColor Red; continue }
    }
    $hechos++
}

Write-Host ""
Write-Host "Listos: $hechos de 721" -ForegroundColor Green
if ($formas.Count -gt 0) {
    Write-Host "`nSe uso una forma alternativa en $($formas.Count) casos:" -ForegroundColor Yellow
    $formas | ForEach-Object { Write-Host "  $_" }
}
if ($faltan.Count -gt 0) {
    Write-Host "`nSin icono ($($faltan.Count)):" -ForegroundColor Yellow
    $faltan | ForEach-Object { Write-Host "  $_" }
}
if ($grandes.Count -gt 0) {
    Write-Host "`nMas grandes que el hueco de ${HUECO_W}x${HUECO_H} (la app los reducira): $($grandes.Count)" -ForegroundColor Yellow
    $grandes | Select-Object -First 15 | ForEach-Object { Write-Host "  $_" }
}
Write-Host "`nCopia la carpeta  $dirT3x  a la SD como  sd:/pokemon_iconos/"
