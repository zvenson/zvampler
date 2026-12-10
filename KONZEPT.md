# ZVAMPLER – Sample-alles-Sampler für VIBE FM (Konzept, 28.10.2026)

Arbeitsname, der echte Name kommt noch. Die Idee: ein schneller, spielerischer Sampler im Geist der Handy-Sampler, die
Beatmaker lieben (sampeln, schneiden, auf die Pads, Pattern, resampeln). Aber mit **echter Hardware**: 16 Pads,
Encoder, Audio-Eingang. Eigene Identität, **keine Kopie** einer bestehenden App (weder UI noch Namen noch Abläufe 1:1).
Nativ im VIBE FM SDK, als Vorzeige-Firmware neben OberVave.

## Leitlinie (Sven, 29.10.2026)

**Fun to use – einfach, aber trotzdem mächtig.** Das, was die MPC geil macht, und das, was Koala geil macht – in eigener
Form, nichts 1:1 übernommen:

- **Kein Menü zwischen Geräusch und Pad.** REC + Pad halten = aufnehmen, loslassen = spielbar. Sample rein, CHOP, zack.
- **Die Pads sind das Instrument** (MPC): Anschlag, FULL LEVEL, kurze Latenz, ein neuer Schlag schneidet den alten ab.
  Später: Note Repeat, Swing, 16 Levels (ein Sample über 16 Pads in Tonhöhe/Stärke).
- **Tempo und Spieltrieb** (Koala): alles sofort hörbar, nichts zerstört (Start/Ende/Slices sind nur Marker), Resample
  und Performance-FX als Kern statt als Extra.
- **Offen als Basis**: GPL-3.0-or-later (NOTICE; seit 10.12.2026, Ableger bleiben offen), klar getrennte Teile (siehe unten), jeder kann darauf eine Drum-Machine,
  einen Looper oder einen anderen Sampler bauen.

## Der Kern: in 10 Sekunden vom Geräusch zum Beat

1. **REC halten**: IN 1 (Mic, Line, Hi-Z) oder der Ausgang einer anderen Quelle wird aufgenommen. Das Sample landet
   auf dem ausgewählten Pad. Optional mit Schwelle (startet beim ersten Ton).
2. **Pad spielen**, sofort. Das Display zeigt die Wellenform, Start und Ende liegen auf Encoder 1/2.
3. **CHOP**: das Sample automatisch auf 16 Pads verteilen, nach Transienten, gleichmäßig oder nach Beats (BPM-Erkennung
   aus dem PLAYER-DJ).
4. **Pattern**: Pads live einspielen (Quantisierung einstellbar) oder im Step-Raster setzen.
5. **RESAMPLE**: das laufende Pattern mit allen Effekten als neues Sample auf ein freies Pad. Damit baut man weiter.

## Klang je Pad

- Pitch, ±24 Halbtöne (mit Tonhöhe: kein Timestretch in Version 1)
- Start, Ende, Fade, Rückwärts, Loop
- Hüllkurve (Attack, Release), Gain, Pan
- One-Shot oder Gate (spielen, solange gehalten)
- Choke-Gruppen (Hihat offen/zu)
- **Keys-Modus**: ein Pad chromatisch auf den 25 Tasten spielen (Melodie aus einem Vocal-Schnipsel)
- Lo-Fi pro Pad: Bitcrush, Samplerate-Reduktion (vorhandenes Wissen aus zp12)

## Effekte

- **Pro Pad**: Filter (LP, HP, wie im PLAYER-DJ), Bitcrush, Drive
- **Master**: Kompressor (von VOX), Delay, Hall, Tape/Vinyl-Färbung
- **Performance-FX** auf den Pads 9–16 (gehalten = an): Stutter/Repeat 1/4–1/32, Tape-Stop, Filter-Sweep, Reverse,
  Gate. Live über alles, auch beim Resampling.

## Muster und Songs

- 16 Patterns, 1–4 Takte, Swing
- Pattern-Kette als Song
- Tempo, MIDI-Clock in und out (SDK 9), DAW-Sync im Plugin (SDK 8)

## Bedienung (UI-Standard OberVave 3: volle Breite, große Schrift)

- K1–K6: **SAMPLE · ENV · FX · CHOP · SEQ · SONG** (in Anlehnung an SOUND ENV LFO ARP FX SEQ)
- Pads 1–16: Samples spielen. Bei gehaltenem SHIFT: Pad auswählen ohne zu spielen.
- REC, PLAY, STOP: aufnehmen, Pattern starten, Pattern stoppen
- Encoder 1–4: die Werte der Seite, A/B: Hüllkurve oder Effekt-Mix, DATA: Auswahl, Zoom in die Wellenform

## Speicher (Hardware: A53, 1 GB)

- Samples als 16 Bit im RAM: **32 MB** (eine Firmware darf höchstens 64 MB Speicher haben, Protokoll 3) – 5,8 Minuten Mono
  oder 2,9 Minuten Stereo bei 48 kHz; ein Sample höchstens 5 Minuten. Mehr nur mit einer Protokoll-Änderung.
- Samples als WAV über SDK-13-Medien nach `VIBE FM/sampler/` (VIBE: `/root/vibe-media`), nicht in den eigenen Speicher.
  Das **Kit** (welche Datei auf welchem Pad, wie es spielt) liegt im eigenen Speicher (`kit.bin`, 17 KB) und lädt die
  Dateien beim Start wieder. Im Plugin: das Kit im DAW-Projekt, die WAVs im Medien-Ordner.
- Import: WAV (8/16/24/32 Bit, Float) und MP3 aus der Musik-Sammlung (minimp3, CC0, wie im PLAYER)

## Was wir schon haben (Wiederverwendung)

| Teil | woher |
|---|---|
| MP3/WAV lesen, BPM und Beat-Erkennung, Wellenformen | PLAYER / DJ |
| DJ-Filter, Auto-Gain | PLAYER / DJ |
| Aufnahme vom Eingang, Looper, Kompressor | VOX |
| Sequencer, Patterns, Transport, Clock | GROOVE, example-seq |
| Lo-Fi-Charakter | zp12 (nur als Vorbild, ist GPL und konvertiert) |

## Etappen (Stand 29.10.2026 abends: alle gebaut, Version 1.0, nur im Emulator getestet)

1. **Sampeln, chopen, spielen** – Aufnahme von IN 1 (REC + Pad), Import WAV/MP3, 4 Bänke à 16 Pads, Start/Ende/Pitch/
   Fein/Hüllkurve/Gain/Pan, 1-SHOT/GATE/LOOP, rückwärts, Wellenform mit Zoom, CHOP (HITS / EVEN, auf die nächste freie
   Bank, danach live), Tasten chromatisch, Speichern als WAV, Kit kommt nach Neustart wieder, Demo-Kit.
2. **Keys-Modus** (die Tasten spielen das gewählte Pad), Choke-Gruppen. *Offen:* CHOP nach Beats, Slices einzeln
   verschieben, 16 Levels.
3. **SEQ** – 16 Patterns à 1–4 Takte, sample-genau (der Block wird an jedem Ereignis geteilt); live mit Quantisierung
   (dort, wo es gehört wurde: `vibe_event_heard`), Step-Raster auf den Pads, **Note Repeat** (SEQ halten + Pad, SHIFT+SEQ
   = Latch), Swing, Metronom, Undo, Clear, Copy, Erase; Patternwechsel am Ende; DAW/MIDI-Clock (TRANSPORT) führt,
   MIDI-Clock-Ausgang.
4. **FX** – pro Pad Filter (ein Knopf: LP ← → HP), Resonanz, Drive, Crush, Sends; Master: Ping-Pong-Delay im Tempo,
   Hall, Glue-Kompressor, Tape (Sättigung, Wow, Knistern), Lautstärke; **Performance-FX** auf Pads 9–16 (Stutter 1/4–1/32,
   Tape Stop, Reverse, Filter-Sweep, Gate).
5. **RESAMPLE und SONG** – SHIFT+REC nimmt genau einen Durchlauf des Beats (oder den Song) aufs nächste freie Pad;
   Song = Kette aus Patterns × n; **EXPORT** = der Beat/Song als WAV nach `VIBE FM/sampler/`.
6. **Feinschliff** – Demo-Kit + Demo-Beat (2 Patterns, Song), Spickzettel. *Offen:* Video, Handbuch, Name.

## Aufbau (für alle, die darauf bauen)

| Datei | was |
|---|---|
| `smp_core.h` | das Modell: Sample-Speicher (Pool, wird beim Löschen zusammengeschoben), Samples (Rate, Kanäle, Spitzen je 256 Frames), Pads (zeigen auf ein Sample – mehrere Pads teilen eins) |
| `smp_voice.h` | 24 Stimmen, Hermite-Lesen, Hüllkurve, Pitch über die eigene Rate des Samples |
| `smp_rec.h` | Aufnahme von IN 1, Schwelle mit 20 ms Vorlauf, Mithören |
| `smp_media.h` | Browser, WAV/MP3 laden (in Stücken, aus Ereignissen und draw), WAV schreiben, Kit |
| `smp_chop.h` | CHOP: HITS (aus den Spitzen, genau nachgesucht) und EVEN |
| `smp_seq.h` | Sequencer, Note Repeat, Swing, Metronom, Song, gespeichert in `seq.bin`, der Demo-Beat |
| `smp_fx.h` | Master (Delay, Hall, Kompressor, Tape) und Performance-FX |
| `smp_ui.h` | Bedienung und Bild (OberVave-3-Stil) |

Ein Ablauf (kein `VIBE_PARALLEL_AUDIO`): Der Pool darf sich zwischen zwei Audio-Blöcken bewegen. Später für das Gerät
prüfen: MP3-Laden (12 Frames je Aufruf) und Zusammenschieben großer Pools im selben Ablauf wie der Ton.

Tests: `build/test-sampler/*.json` (dazu beat = Demo-Beat + Perform + Song, live = einspielen, Repeat, Step, Export, Neustart) mit `node tools/wasmtest.mjs build/sampler.wasm <test> <out>` (rec = REC + Pad,
load = Browser, WAV, CHOP, Speichern, MP3; kit1/kit2 = Kit nach Neustart).

## Wünsche von Sven (29.10.2026 abends – seit 1.6 gebaut: Spurtyp, TRACKS-Modus, MUTE GRP auf ENV, Spur-Kanal FX → TRACK)

- **Spurtyp:** Ein Kasten (eine Spur, T1–T16) ist entweder eine **Sequenz** (nimmt Pads und Tasten auf, eigene
  Loop-Länge) oder **nur ein Sample**. Man soll ihm ansehen, welcher Typ er ist. Draufdrücken spielt das Sample als
  One-Shot oder schaltet die Spur stumm.
- **Mute pro Spur:** gehört zu beiden Typen (MUTE-Modus wie bei JJOS gibt es seit 1.2).
- **Mute-Groups für Samples:** Samples schalten sich gegenseitig ab (Hi-Hat zu schneidet Hi-Hat offen). Gibt es als
  CHOKE pro Pad schon (FX → F2 SEND, Encoder 3), liegt aber versteckt: sichtbar und schneller erreichbar machen.
- **Effekte:** klären, wie sie zu den Spuren passen (heute: pro Pad Filter/Drive/Crush + Sends, Master Delay/Hall/Glue/Tape,
  Perform-FX).

## Die Spur-Seite (1.9, 30.10.2026 – Svens Wunsch nach dem JJOS-Track-View)

Auf SEQ öffnet **ENTER oder DATA drücken** auf einer Kachel die eigene Seite der Spur (`trk_in`, `draw_trk()`): die Noten
auf einer Zeitleiste über die Loop-Länge, je Sound eine Zeile (die meistgenutzten zuerst, bis 8), Takt-/Schlaglinien,
Playhead. **DATA** wandert durch die Noten (nach Zeit sortiert, `trk_index()` baut die Liste nur nach einer Änderung neu –
`seq_gen`), **A** verschiebt die gewählte Note im Quant-Raster (OFF = 1/16, SHIFT = 1/64), **B** = Velocity, **F6** löscht sie;
die erste Änderung einer Note legt den UNDO-Stand an. Encoder 1 = Takte, 2–4 = der Kanal der Spur (Vol, Filter, Hall).
F1 STEP (Pad = Schritt des gezeigten Takts, DATA = Takt), F2 SOLO (alle anderen stumm, nochmal = zurück), F3 UNDO,
F4 CLR TRK, F5 TYPE. Die Pads spielen frei über die Spur, REC nimmt hinein auf. ENTER/RETURN = zurück zu den 16;
K1–K6 und BANK −/+ schließen die Seite. Sample-Spur: die Wellenform groß, sonst dieselben Tasten. Offen: Spur kopieren
(Notenlänge seit 1.12). Test: `build/test-sampler/tp.json` (Screenshots t0–t9).

## Noten bearbeiten (1.12, 30.10.2026 – Svens Wunsch „anwählen, löschen, verschieben, quantisieren – so wie bei sloop“)

Auf der Spur-Seite wählt **DATA** eine Note; **F1** erweitert die Auswahl (`trk_scope`): NOTE → SOUND (alle Noten dieses
Sounds) → BAR (alle im Takt der Note) → ALL. Gewählt ist, was `EVF_SEL` trägt (Bit in `ev_t.flags`; `seq_place` löscht nur
noch `EVF_SKIP`, beim Speichern fallen alle Flags weg). Mit Auswahl gehören Knöpfe und F-Tasten den Noten: **A** verschiebt
alle im Raster (SHIFT 1/64), **B**/Enc 2 Velocity, Enc 1 **LENGTH** (zur nächsten Rasterlinie), Enc 3 **SOUND** (alle aufs
nächste Pad mit Sound), Enc 4 **GRID** (= die Quant-Einstellung, OFF zählt als 1/16) · F1 Auswahl · F2 **QUANT** (Doppelte –
gleicher Sound, gleicher Tick – fallen raus, die lautere bleibt) · F3 UNDO · F4 **COPY** (die Auswahl direkt hinter sich,
Abstand = ihre Taktspanne; reicht die Spur nicht, wächst sie bis 8 Takte; danach sind die Kopien gewählt, nochmal = weiter)
· F5 DONE · F6 **DELETE**. RETURN nimmt erst die Auswahl weg, dann die Seite. Ohne Auswahl wie in 1.9.
**STEP** wie bei sloopDX: leerer Step antippen = gesetzt, gesetzter Step antippen = weg, **halten + Regler** = diese Note
bearbeiten (A, B, LENGTH, SOUND), mehrere halten = alle zusammen (`step_held`, `step_edit`). Test: `build/test-sampler/ne.json`
(Screenshots n1–n9, s1–s3). Hinweis: tp.json t5 zeigt jetzt QUANT statt SOLO (die Note ist nach F6 noch gewählt).

## Schnittpunkte von Hand (1.10, 30.10.2026 – Svens Wunsch 1 „Slice to pad“)

Auf CHOP findet HITS/EVEN die Schnitte wie bisher; danach: **DATA** wandert durch die Schnitte (gelbe Marke), **B**
verschiebt (bis 1.11 sollte es A sein, A/B = ATTACK/RELEASE fingen es aber vorher ab – ging nie) den gewählten (SHIFT fein, nie über die Nachbarn), **F1 ADD CUT** setzt einen Schnitt dort, wo das Sample
gerade spielt (sonst in die Mitte des gewählten Slices), **F2 DEL CUT** nimmt ihn weg, **F3 AUTO** holt die gefundenen
zurück. Von Hand gesetzte Schnitte (`chop_manual`, `mcut[]`) gelten für dieses eine Sample, bis MODE/SLICES/SENS gedreht
werden. ENTER/K4 legt sie wie gehabt auf die Bank, nach dem Chop bleibt alles live. Test: `build/test-sampler/cp.json`.

Tasten = Schnitte (C3 = CUT 1 …, B verschiebt) war am 30.10. kurz drin und ist wieder raus – am Gerät ging danach
die Pad-Wahl über MIDI-Noten nicht mehr („kann keine Samples mehr wählen“); erst mit einem eigenen Modus neu versuchen.
SHIFT-Halten zeigt seit 1.12 keine Hilfe-Karte mehr (Sven: nicht gewollt), das SEQ-Panel bleibt.

## Tasten: KEYS PAD / KEYS MEL (1.12, 30.10.2026 – Svens Wunsch „melodisch als Extra-Funktion, sonst Schnitte/Pads“)

Die Tasten (VIBE-Tasten und MIDI auf jedem Kanal außer 10 – also die MPK-Tasten) sind standardmäßig **KEYS PAD**
(`keys_pad()` in smp_ui.h): jede Taste ein Pad der aktuellen Bank wie ein Pad-Schlag (C3 = Pad 1, C#3 = Pad 2 …, alle
16 Halbtöne wieder von vorn), auf **CHOP** ein Schnitt, gehört ab ihm bis zum nächsten – auch vor dem Chop (die Stimme
liest dann `[ra, rb)` statt START–END), das gewählte Pad bleibt. **F6** (SAMPLE/ENV/CHOP) schaltet auf **KEYS MEL**: das
gewählte Pad chromatisch, C4 = Original (tiefer = langsamer – kein Timestretch). FULL LEVEL liegt seither auf SHIFT+F6.
MIDI-Noten 36–99 auf **Kanal 10** sind weiter die 64 Pads (vorher galt das für jeden Kanal – darum wählten die MPK-Tasten
Pads). Nicht gespeichert: nach dem Start immer KEYS PAD. **Auf CHOP spielen auch die Pads ab ihrem Schnitt** (`chop_hear()`, Svens Wunsch: „mit den Pads die Chops spielen, er wechselt sonst immer zum Sample“); SHIFT + Pad wählt ein anderes Pad zum Choppen; KEYS PAD läuft über denselben Weg wie die Pads. Test: `pc.json`. **Bank am MPK:** SHIFT + TAP TEMPO = nächste Bank wie MENU (Sven 30.10.: TAP allein muss Standard bleiben = dieselbe Seite nochmal, blättert die Tabs – FX: PAD/SEND/SPACE/MASTER/TRACK; TAP = Bank war kurz auf dem Gerät und ist wieder raus); Test `tb.json`. Test: `build/test-sampler/kb.json`.

## QUALITY pro Pad und GROOVE (1.10 – Svens Wünsche 3 und 4)

**QUALITY** (FX → PAD, Encoder 4, ersetzt CRUSH; `pad_t.qual`, im Kit im freien Byte `pad2`): HI · 12 BIT 44K · 12 BIT 40K ·
12 BIT 26K · 8 BIT 22K · 8 BIT 11K – in der Stimme ein Phasenzähler auf die niedrige Rate (Frame halten) plus
Quantisierung auf die Bits (`QL_RATE`, `QL_BITS` in smp_voice.h). Alte Kits: ein CRUSH-Wert wird beim Laden zur Stufe.
Keine Markennamen: die 12-Bit/26-kHz-Stufe ist der Klang der alten Drum-Maschine, heißt aber nur so.
**GROOVE** (SEQ, SHIFT+F6): Swing-Presets STRAIGHT 50 · LIGHT 54 · CLASSIC 58 · HEAVY 62 · DEEP 66 · TRIPLET 67 auf dem
16tel-Swing; Encoder 2 bleibt stufenlos und nennt den Namen, wenn er eine Stufe trifft. Test: `build/test-sampler/q.json`.

## Drag & Drop (1.11, 30.10.2026 – Svens Wunsch 5, Host-Seite von Sven im SDK 14)

`vibe_media_dropped(0,…)` in `vibe_on_init` meldet dem Host, dass diese Firmware Dateien nimmt. Kommt `VIBE_EV_MEDIA` mit
`VIBE_MEDIA_EV_DROPPED` (value = wie viele warten), holt `drop_take()` (smp_media.h) die älteste: aufs Pad, auf dem sie
losgelassen wurde, sonst aufs gewählte Pad (volles → nächstes freies der Bank), dann `ld_start` wie beim Browser. Weitere
wartende Dateien holt `md_work`, sobald die vorige geladen ist (`drop_wait`). Nicht im Node-Testhost prüfbar (op 13 gibt
es dort nicht) – nur im Plugin / Browser.

## Count-in (1.13, 30.10.2026 – Sven: „Count in brauchen wir“)
Aufnahme aus dem Stand (REC auf SEQ/SONG, SHIFT/REC + PLAY) zählt einen Takt vor, wenn das Metronom auf REC oder ON steht; OFF = sofort. Kein eigener Schalter (Sven: keine neuen Kürzel) – das Metronom ist der Schalter. `seq_start(rec)` startet den Count-in (`cnt_on`, Takt aus `clk`), `cnt_fire()` in `seq_fire` gibt die Schläge (Toast COUNT-IN 1–4, Kopf: gelber Punkt) und ruft dann `seq_go(1)`. Schläge im letzten Achtel des Vorzählens (`cnt_early`) werden auf die Eins geschrieben. STOP, REC oder PLAY brechen ab (PLAY startet dann ohne Aufnahme). Nicht gespeichert, nichts am seq.bin geändert. Test ci.json.

## LOAD: COPY THIS PAD / EMPTY THIS PAD (1.17 – seit 1.18 im PAD-Menü, nicht mehr in LOAD)
Die Quellenliste (oberste Ebene von LOAD) endet mit zwei Zeilen für das gewählte Pad: **+ COPY THIS PAD** – ENTER, dann das Ziel-Pad antippen (20 s, Bankwechsel erlaubt, belegtes Ziel: 2×, dasselbe Pad oder RETURN = abbrechen); kopiert wird das ganze Pad (gleiches Sample, START/END, Einstellungen) – so landet ein einzelner Chop auf einem beliebigen Pad. **X EMPTY THIS PAD** – ENTER 2×, weil das MPK kein STOP hat (STOP + Pad 2× bleibt).

## LOAD: ◀ BACK (1.13)
In jedem Ordner steht oben „..“ (BACK) – das MPK hat kein RETURN, man kam nicht zurück. Ein frischer Ordner zeigt auf den ersten echten Eintrag, beim Hochgehen auf den Ordner, aus dem man kam. Test bb.json.

## QUANT ALL (1.13)
Spur-Seite ohne Auswahl: F6 = QUANT ALL (vorher DEL NOTE, das ohne Note nichts tat). Sven: „ALL gibts nicht“ – der Weg DATA → F1 ×3 → F2 war unauffindbar. Test qa.json.

## Automation (1.14, 30.10.2026 – Sven: „Reglerbewegungen sollen gespeichert werden, und bearbeitbar“, gewählt: mit Linien-Editor)
Punkte `ap_t {tick, trk, prm, v}` im `pat_t` (MAXAP 1024 pro SEQ) – UNDO, SEQ kopieren, CLR TRK/CLR ALL wirken mit. Regler: VOLUME FILTER DELAY REVERB PAN des Spur-Kanals (nicht die Pad-Regler). `auto_apply()` einmal pro Block (main.c): `CHE` = CH, Spuren mit Linie bekommen deren Wert an ihrer Loop-Position (gerade Linien, über das Loop-Ende zum ersten Punkt); Stimmen und `chan_run` lesen `CHE`. Aufnahme `auto_touch()`: REC läuft + Regler gedreht → Punkt auf 1/32 (AP_Q), seit dem letzten Punkt Überfahrenes fliegt raus (Touch, 400 ms); während des Drehens spielt der Regler selbst, nicht die Linie. Ohne REC an einer automatisierten Linie gedreht: Hinweis. Editor: Spur-Seite F5 AUTO (`draw_auto`, `auto_encoder`), TYPE nur noch SHIFT+F3. SMOOTH = 1-2-1-Mittel, dann Punkte auf der Geraden (1 % Toleranz) raus. Gespeichert als SEQ4 (nach den Events je SEQ: na + Punkte); SEQ3/SEQ2/SEQ1 werden gelesen. Tests au.json (aufnehmen, glätten, bearbeiten), au2.json (neu laden).
Offen: Pad-Regler (Filter, Pitch … pro Sample), Kurvenformen, Automation auf der 16er-Übersicht anzeigen.

## Offen

- Name: **ZVAMPLER** (Zven + Sampler, fest seit 30.10.2026), ID bleibt `sampler`
- Lizenz: **GPL-3.0-or-later** (Sven 10.12.2026, vor der ersten Veröffentlichung; 31.10.–10.12. Apache-2.0, davor GPL-3.0):
  Nennung Pflicht (NOTICE), Ableger bleiben offen unter GPL, Verkauf erlaubt, der Name ZVAMPLER nicht. Lockern kann Sven
  als Autor später jederzeit, verschärfen nicht. Eigenes Repo zvenson/zvampler, nicht im SDK-Repo.
- Timestretch (Tempo ändern ohne Tonhöhe): später, rechenintensiv

## Bedienung über sechs Bereiche mit Unterseiten (1.18, 30.10.2026)
Svens Wunsch: alles auf den sechs K-Tasten, jede mit Unterseiten wie bei OberVave – dieselbe K-Taste nochmal bzw. TAP TEMPO am MPK = nächste Unterseite, die Unterseiten als Chips in der zweiten Kopfzeile. Keine Overlays und keine SHIFT-Ebenen mehr, die man kennen muss.

| K | Bereich | Unterseiten |
|---|---|---|
| K1 | SAMPLE | EDIT · LOAD · RECORD · PAD (Liste: MODE, DIRECTION, KEYS, LEVEL, SAVE, SAVE ALL NEW, COPY TO ANOTHER PAD, EMPTY THIS PAD) |
| K2 | SOUND | ENV · FILTER · SEND (alles pro Pad) |
| K3 | FX | SPACE · MASTER · PERFORM (Pads 9–16 nur, solange PERFORM offen ist) |
| K4 | CHOP | – (K4 nochmal / TAP = choppen) |
| K5 | SEQ | TRACKS · TRACK · AUTO · MIX (Spurkanal, früher FX F5) · SETUP (früher SHIFT halten + SHIFT-F-Ebene: METRO, LAUNCH, TYPE, CLR ALL, COPY, GROOVE) |
| K6 | SONG | – |

Technisch: Die Zustände bleiben, wo sie waren (page, ov, fx_sub, perform, trk_in, auto_on, neu seq_setup, padmenu); view_now() liest die Unterseite daraus, view_go() setzt sie. Jeder Bereich merkt sich seine letzte Unterseite. K5 getippt = nächste Unterseite, gehalten mit Pads = NOTE REPEAT. BANK −/+ = Bereiche. RETURN aus PAD/SETUP/LOAD-Wurzel/MIX = Grundseite des Bereichs. COPY/EMPTY stehen nicht mehr in der LOAD-Liste. SHIFT allein hat keine Anzeige mehr; die F-Tasten auf FX sind leer. Tests vw.json (alle Unterseiten), pm.json (TAP + PAD-Menü + Kopieren).

## 2.0: Projekte (31.10.2026)

Svens Wunsch: wie auf der alten MPC mehrere Projekte gleichzeitig im Speicher, jedes mit seinen Sample-Bänken und
SEQs, und live zwischen ihnen wechseln – ganze Live-Sets.

- **Speicher**: 256 MB Samples (POOL 128 M Werte, `firmware.json` `"memory_mb": 320`), 128 Samples. Ein Sample, das
  geht, lässt ein Loch; `pool_gc` schließt es 256 KB pro Audio-Block, gespielt wird dabei weiter (`smp_v` liest auch
  mitten im Verschieben). Ein Aufnehmen/Laden schreibt ab `W.base`.
- **Projekt** (`smp_prj.h`): bis 8 (`NPRJ`). Pro Projekt `PADS[k]`, `PATS[k]`, `SONGS[k]`, `CHS[k]`, `TTYPE/TSLOT[k]`,
  `MFS[k]`; die alten Namen `PAD`, `PAT`, `SONG`, `CH`, `MF` zeigen aufs laufende (`prj`). Tempo, Swing, die SEQ, das
  gewählte Pad … liegen beim laufenden in den Globalen, bei den anderen in `PV[k]` (`prj_keep`/`prj_take`).
- **Samples geteilt**: dieselbe Datei in zwei Projekten liegt einmal im Speicher (`lq_share` beim Laden, `prj_copy`).
  Ein Sample geht erst, wenn kein Pad irgendeines Projekts es mehr hat (`smp_refs` über alle).
- **Wechsel**: gestoppt sofort, läuft der Beat am Ende der SEQ (`prj_next`, `seq_fire`). Was das alte spielt, klingt
  mit seinen eigenen Pads aus (`voice_t.prj`), gehaltene Noten und Loops werden losgelassen. Das neue Projekt startet
  mit seinem Tempo von vorn.
- **Gespeichert**: im eigenen Speicher `p1/kit.bin`, `p1/seq.bin` … und `set.bin` (welche Plätze, Namen, das
  laufende). Ein Stand von vor 2.0 (`kit.bin`/`seq.bin`) wird Projekt 1, die alten Dateien bleiben liegen.
- **Bedienung**: K6 SONG · PROJECT. Pad 1–8 / DATA + ENTER = spielen, F1 NEU, F2 COPY HERE, F3 CLEAR (2×).

- **Send-Effekte**: DELAY und REVERB (je eine eigene FX-Seite, SPACE war missverständlich – Sven 31.10.), dazu MOD
  (Chorus oder Flanger: modulierte Verzögerung, rechts eine Vierteldrehung versetzt) und PHASER (4/6/8 Allpässe
  200 Hz–3,2 kHz, Feedback). MOD und PHASER kommen nass zurück, nur Spuren senden hin (`TSNDS[k][t][SND_N]`,
  `chan_run`), Parameter `FX2S[k]`, gespeichert als `p<n>/fx.bin` (FXB2); ohne Send schlafen sie (3 s Ausklingen).
- **Crusher ist ein Insert** (Sven: „eher ein Insert-Effekt“): pro Pad auf SOUND · CRUSH – QUALITY (die 12/8-Bit-
  Stufen) und CRUSH (stufenlos: weniger Bits, länger gehalten; `pad_t.crush`, seit 1.10 im Klangpfad, jetzt wieder
  bedienbar). Ein Send-Crusher war kurz drin und ist wieder raus. Drive gibt es pro Pad (SOUND · FILTER) und im
  Master (TAPE).
- **Send-Board** SEQ · SENDS: 16 Spalten × 4 Sends, DATA/B = Spur, Encoder 1–4 = Delay, Reverb, Mod, Phaser.
  Pads senden weiter nur an Delay und Reverb (SOUND · SEND).

- **Projekt / Set als Datei** (PROJECT F4 SAVE, F5 LOAD, F6 SAVE SET): geschrieben wird nur auf die Karte (der VIBE
  hängt USB-Sticks nur lesend ein), nach „VIBE FM/sampler/<Name>.zvp“ bzw. „SET.zvs“. Inhalt: die Dateien des Projekts
  aus dem eigenen Speicher (kit.bin, fx.bin, seq.bin) als ein Paket (`arc` in smp_core.h: `st_write`/`st_read` statt
  `vibe_store_*`), die Samples per Pfad – nur im Speicher liegende (Aufnahme, Chop, Resample) werden vorher als WAV
  gespeichert. Laden: in den gewählten Platz (.zvp) oder alle Plätze (.zvs, nur gestoppt); die Samples kommen wie bei
  einem Kit (lq, geteilt). Ein Projekt auf einem anderen Gerät braucht die Samples unter denselben Pfaden.

- **MIDI-Spuren** (Sven 31.10.: „MIDI out pro Spur“): Spurtyp TT_MIDI (SETUP F3 TYPE: SEQUENCE → SAMPLE → MIDI OUT),
  `tslot` = Kanal (MIX, Encoder 1). `ev_play` schickt Note-On sample-genau (`vibe_midi_send_at`, `seq_off`), das Note-Off
  über die REL-Liste (`ch`); Pad = Note 36 + Pad, Taste = ihre Note. Live auf einer gewählten MIDI-Spur gehen Pads und
  Tasten auch nach draußen statt in den Sampler. Kein Hängen: Stop, Neustart, Projekt-Wechsel und Typ-/Kanalwechsel
  schicken die offenen Note-Offs (`rel_midi_all`). Test mid.json.
- **OberVave als Engine** (Sven 31.10.: „MIDI-Spur, dann Synth-Engine wählen, wenn man eine will, sonst extern“;
  der Synth-Teil ist sein eigener Code, GPL wie OberVave): `obv.c` als eigene Übersetzungseinheit mit den kopierten
  `obv_dsp.h obv_params.h obv_tables.h obv_engine.h obv_patches.h` (Stimmen, Filter, Hüllkurven, LFO, Arp, 70
  Programme); OberVaves Sequencer, Mixer, Effekte, MIDI-Out sind Stubs. Schnittstelle `obv.h` (`ob_*`). Eine MIDI-Spur
  hat `TOB[t]` {dest, prog, cut, res} (gespeichert als `obv.bin`); dest OBERVAVE → `trk_ch` = 16 + Part, `midi_note`
  geht an `ob_note` (Frame im Block, 16-Frame-Raster der Engine). `obv_run` pro Block: Parts folgen den Spuren
  (`obv_sync`), Ausgabe in den Spur-Bus `TB[t]`. Höchstens 4 OberVave-Spuren (NPART). - **Worker-Jobs** (SDK 17, Protokoll 8): Part 0 rechnet im
  Audio-Ablauf, Parts 1–3 als Jobs auf Kern 1–3 (`VIBE_JOBS(3)`, `vibe_on_job`, `obv_run` in smp_seq.h); gemischt wird
  nach `vibe_jobs_wait`. Dafür gehört in unserer Kopie der Engine jedem Part alles Eigene: seine acht Stimmen
  (`PART_LO`, `voice_alloc` nur dort), Zufall (`part_t.rnd`), Zähler (`vseq_p`, `rr_p`), Notenschlange (`obq[p]`),
  Vorlauf (`ahead[p]`); der Arp-Aufnahme-Ring ist aus. Test jb.json: vier OberVave-Spuren, Jobs 0-1-2 und 2-1-0
  bitgleich (wasmtest-Kopie mit `vibe_wasm_jobs_reverse`).

Noch offen für 2.0: Namen ändern,
Kit einzeln laden, Test im Browser (320 MB) und im Plugin.

- **SYNTH-Spurtyp und SYNTH-Seite** (Sven 31.10.: „OberVave direkt beim Track, Synth als Reiter“): TYPE (Spur-Seite F5,
  SETUP F3) SEQUENCE → SAMPLE → MIDI OUT → SYNTH; intern weiter TT_MIDI + `TOB[t].dest`. K5 hat bei einer SYNTH-Spur die
  Unterseite SYNTH (`syn_on` im `trk_in`, `draw_synth`, `syn_encoder`): DATA = Seite (`ob_page`: PLAY + OberVaves Seiten
  ohne Chorus/Delay/Reverb), 1–4 = Werte, B = Spur, F6 RELOAD. `tob_t` {dest, prog, own, v[OB_NV]}: `own` = eigener Klang,
  `obv_sync` setzt ihn je Block mit `ob_patch`. Datei obv.bin jetzt OBB2, OBB1 (cut/res) wird umgerechnet. MIX zeigt bei
  SYNTH den normalen Kanal, bei MIDI OUT nur den Kanal. F5 AUTO der Spur-Seite → TYPE (AUTO über K5). Test sy.json.
- **Loop-Tempo und feiner Pitch** (Sven 31.10.): `loop_bpm` – START..END ab 1 s als 1…64 Schläge, die Zahl mit Tempo
  70–180 am nächsten am SEQ-Tempo; angezeigt mal 2^((PITCH+FINE/100)/12). FINE 1 ct pro Raste, SHIFT 0,1. Test lp.json.

- **2.3 – Touch und die zwei Encoder** (Sven 10.12.2026 am VIBE Micro: „auf touch die Wellenformen schieben und
  Startpunkte verändern“, „A und B fast überall ohne Funktion – Verschwendung“): `firmware.json` sagt `"touch": "drag"`,
  jedes Ziehen gehört damit uns. `touch()` (Kontroll-Ablauf): senkrecht ziehen = der Regler der Spalte (das machte vorher
  der Host), waagerecht ziehen fasst an, was die Zeichnung in `DRG[]` hinterlegt hat (`drag_at`, wie `hit_at` für Tipps):
  START, END, einen Schnitt, die gezoomte Welle. Der Frame geht als `CMD_DRAG` in die Queue (ganzzahlig über
  `down` + `midi[3]`, ein float trägt nur 24 Bit), `drag_do` im Audio-Ablauf setzt ihn. Die Ansicht hält unter dem Finger
  still: SAMPLE `vw_fix` / `vw_a` (bis ein Regler START / END dreht), CHOP `cv_fix` / `cv_a`. Ein Tipp auf die Pad-Karte
  der Kopfzeile öffnet das Touch-Feld (die einzelnen Kästchen waren zu klein). A = `pad_step` überall, wo A frei war;
  B = Regler `knob_sel` (Tipp auf die Spalte, `HK_KNOB`, Marke „B“ in `columns()`), außer SEQ, CHOP, FX SENDS / MIX und
  Dialogen. ATTACK / RELEASE sind nur noch SOUND · ENV. Auf der MPC Sample bleibt alles beim Alten (`!mpc`). Getestet
  mit `tools/wasmtest.mjs` (Touch = Event-Typ 16) und auf dem Micro.
