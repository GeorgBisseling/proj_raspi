# prof_raspi — Profilierung & SoA-Vorschlag (zur Review, nichts implementiert)

Stand: 2026-12-05, nach Stufe 1 (API-kompatible Modernisierung von optmath).
Messung: Callgrind (valgrind 3.26), Build `-O3 -g`, `PROJDIRECT=1 … -s 300`
(301 Frames, 1.454.659.537 Instruction-Referenzen = **4,83 Mio Ir/Frame**).
FPS-Kontext: 341,8 fps bei `-s 2000` (5,85 s) — vor Stufe 1: 5,84/5,74 s,
d. h. Stufe 1 war korrekt, aber zeitneutral; der Engpass liegt woanders.

## 1. Wo die Zeit steckt (Client-Prozessor; X-Server-Rasterung NICHT enthalten)

| Anteil | Kostenstelle | Belege (Ir-Anteil) |
|---|---|---|
| **~35 %** | **X-Client-Protokoll** | libX11 intern 110M+64M+13M, XFillPolygon 72M, _XGetRequest 44M, _XData32 40M, _XFlushGCCache 34M, XSetForeground 29M, **dazu pthread_mutex_lock/unlock 101M** (Xlib sperrt pro Aufruf) |
| **~17 %** | **Sortieren (Maler-Algorithmus)** | qsort/MSort 152M + tricompare 93M |
| **~18 %** | **optmath-Operatoren (self)** | operator*(vec,vec) 154M (!), operator- 36M, operator*(dbl,vec) 33M, operator*(mat,vec) 27M, vector(int)-Ctor 13M |
| **~9 %** | **Heap-Churn** | free 51M, malloc 46M, operator new 25M, memset 8M |
| ~12 % | Übrige App-Logik | PaintToRegion self 79M, CalcDistTriToEye 60M, Transform/Project ~20M |

Kernaussagen:

1. **Der größte Block ist nicht die Lineare Algebra, sondern das X11-Redeverbot:**
   Pro Dreieck gibt es einen `XFillPolygon`-Aufruf (~3200/Frame) plus
   `XSetForeground`/GC-Cache-Flush — jede Kleinigkeit kostet Puffer-Request,
   Mutex und Protokollbytes. `0x27fa0`/`0x1ead0` sind die libX11-internen
   Request-Bauer (`XDrawPoints`/Poly-Pfade).
2. **qsort + tricompare = 17 %** für eine painter-sortierte Reihenfolge, die
   nie exakt sein muss (der Maler verzeilt's).
3. **operator*(vector,vector) mit 10,6 % self** ist das Dot-Produkt-Schema:
   Aufrufkette + temporäre `std::vector`-Objekte (malloc/new/free-Spur 9 %
   daneben). Genau hier *würde* SoA ziehen — aber es sind nur ~27 % gesamt,
   und ohne SIMD-Ausnutzung nur ein Teil davon.

## 2. Maßnahmen-Vorschläge, nach Wirksamkeit

### A. X-Ausgaben verbilligen (zieht ~35 %, kein SoA)
WICHTIG (Korrektur nach Georgs Einwand): Farb-Batching und Maler-Algorithmus
stehen in Spannung — Maler will Tiefenreihenfolge, Batching Farbgruppen.
Zudem eine Fehlidee von mir: Xlib kann keine Mehrfach-Polygone senden (Protokoll hat
PolyFillPolygon, Xlib exportiert nur Einzel-XFillPolygon). Stufen:

- **A1 (Reihenfolge heilig, kein Umsortieren):** GC-Farbe pro Frame nur bei
  *echter Änderung* setzen (Aktualitätsvariable). **GEMESSEN 2026-12-05:
  kein Hebel.** Farbwechsel-Probe (Zaehler in projgrph.C, PROJC1-Schalter):
  643200 Farbsetzungen vs. 584734 echte Wechsel in 201 Frames — nur 9,1 %
  redundant, weil die Farbformel `distcolor*j/trcount` monoton in der
  Sortierposition j ist und benachbarte Dreiecke daher fast nie dieselbe
  der 64 Farbnummern trifft. Laufzeit -s 2000 alt vs. A1: 5,95 s vs. 5,90 s
  = im Messrauschen; erwartet laut Profil 0,4 % (XSetForeground+GC-Flush
  sind nur 4,3 %, davon fallen nur 9,1 % weg). MD5-neutral bestaetigt.
  -> Code bleibt als Hygiene hinter PROJC1=1, Standard aus.
- **A2 (optional, lockert Maler grob):** K=16 Tiefen-Schalen global sortiert,
  Schalenintern nach Farbe gruppiert. Zwischen Schalen exakt, innerhalb
  naeherungsweise — Ergaenzt die bestehende Quantisierung (TRICOMP eps 0.05).
  Voraussetzung: Farbquantisierung darf nicht an j haengen (sonst greift
  Batching nie, s. A1-Messung). Alleiner spart A2 erneut nur GC-Wechsel,
  nicht Fill-Requests (s.o.).
- **A3 (der eigentliche Fill-Spar-Trick, Maler bleibt exakt): ERLEDIGT
  2026-12-05, implementiert und gemessen.** Kapschaltung `-L` in proj.C ->
  bool local_rendering an PaintToRegion; Geometrie bleibt gemeinsam,
  Aufspaltung erst an der Ausgabe (fill_triangle() in Puffer oder
  XSetForeground+XFillPolygon); pro Frame genau 1 XPutImage. Fallback bei
  Tiefe<24. Messung -s 2000: 6,1 s -> 3,35 s = ~45 % schneller
  (592-605 fps). X-Pfad ohne -L bleibt bitgenau auf den MD5-Ankern;
  -L-Bilder weichen nur an Dreieckskanten ab (2 % der Bytes, eigene
  Fuellregel), fuer -L gilt ein neuer Bildanker.
  Urspruengliche Idee: selbst ins
  Client-RAM rasterisieren (Scanline-Fill, 384x384 = 147k Pixel/Frame, trivial
  fuer die CPU) und 1x XPutImage/XShmPutImage pro Frame. Alle
  XFillPolygon-Kosten (~180M libX11 + 101M Mutex) entfallen, Malerreihenfolge
  wird in der eigenen Software-Pipeline exakt abgearbeitet. Server rasteriert
  nichts mehr. 1994-authentisch (Software-Rendering) + eigenes Lehrstueck.
  Entfernt aber die sichtbare X-Primitives-Schleife -> Geschmacksfrage.

### B. Sortierung verbilligen (zieht ~12 % der 17 %)
- `std::sort` + Indexvektor (inline-Vergleiche) oder
- **Kasten-/Radixsort** auf dem float `avrdist`: O(n), painter-tauglich.

### C. SoA für die Punkt-Daten (zieht realistisch 10–15 %, dazu Heap-Churn fast weg)
Siehe Abschnitt 3 — bewahren die homogenen Koordinaten als Hauptdarsteller.

Realistische Kombination A+B+C bei `-s 5000`: 12 s → **geschätzt 5–7 s**
(Rest: Server-Rasterung, nicht im Profil).

## 3. SoA-Vorschlag, der homogene Koordinaten SICHTBÄR lässt

Deine Sorge nehme ich ernst: SoA darf nicht heißen „4Arrays und irgendein
Shader-Trick“. Vorschlag:

```
struct Punktwolke {            // Storage-of-Arrays, rein datenhaltig
  size_t n;
  std::vector<double> x, y, z, w;   // w = 4. Komponente, IMMER sichtbar
};
```

- **Transformation bleibt die 4×4-Matrix aus dem Unterricht:** pro Matrix-
  element eine Schleife über die Arrays — das ist die homogene Multiplikation
  in ihrer reinsten Form:
  `x'_i = m00·x_i + m01·y_i + m02·z_i + m03·w_i` (der `m03·w`-Term zeigt die
  Homogenität deutlicher als heute, wo er im `vector`-Objekt untergeht).
- **Perspektivische Division als eigener, kommentierter Durchlauf:**
  `for i: sx = …·x_i/w_i` — der Kernpunkt homogener Koordinaten
  (Affiner Teil ↔ Projektivteil) steht dann *expliziter* im Code als jetzt.
- **Altes `vector`/`matrix` bleibt die Didaktik-Ebene** (Kamera, Blickvektor,
  Projektionsmatrix-Aufbau, `ProjiziereVektor`): API unverändert, nur die
  Massenpfade `TransformDots`/`ProjectDotsToPlane`/Dot-Produkte der
  Oberflächenrechnung laufen auf den Arrays.
- **Didaktischer A/B-Schalter:** `PROJTEACH=1` rechnet den_frame_weise
  Referenzpfad (AoS über `vector`) und vergleicht mit dem SoA-Pfad
  (`assert`-artig auf <1e-9). Das *beweist* Nebeneffekt-frei und ist selbst
  ein Lehrstück (Layout ≠ Mathematik).
- **SIMD:** keine Intrinsics schreiben — saubere Schleifen über
  zusammenhängende Arrays, `-O3` auto-vectorisiert: AVX2 auf dem N100,
  **NEON auf dem Pi** (der Pi hat kein AVX, deshalb wäre Hand-SIMD der
  falsche Weg). Genau der Portierbarkeitsvorteil von „SoA + Compiler“.

Aufwand/Schritte (jeweils mit MD5-Regression wie gehabt):
1. C0 (ohne SoA, 1–2 Abende): Puffer-Reuse in `PaintToRegion`
   (temporäre `vector` als Wiederverwendung statt Konstruktion) → frisst
   einen großen Teil der 9 % Heap-Churn.
2. C1: `Punktwolke` nur für dots; `TransformDots`/`ProjectDotsToPlane` umstellen.
3. C2 (optional): Normalen-/Sichtbarkeits-Dot-Produkte auf Arrays.

## 4. Entscheidungsfragen an Georg

1. A zuerst (X-Batching) oder C (SoA) — oder beides in Reihenfolge A→B→C?
   (Profil sagt: A wirkt am meisten, C am nachhaltigsten für den Pi.)
2. Darf `XPutImage` als Endausbaustufe überhaupt, oder ist „gemalt mit
   X-Primitives“ Teil der Demo-DNA?
3. Radixsort für den Maler ok (Stabilität/Exaktheit bewusst opfernd)?
4. `PROJTEACH`-A/B-Vergleichspfad erwünscht (doppelt so langsam im Teach-Modus,
   aber Beweis fürs Klassenbuch)?
