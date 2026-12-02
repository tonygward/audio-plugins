# Hardware sources

Every published figure the hardware-inspired plugins are checked against, where it comes from, and how well that source could be read. Gathered for the hardware audit of 0.5.92 ([audit-0.5.92.html](audit-0.5.92.html)) and used by the reference tests (audio-plugins#397; [README](README.md)). Read on 29 November 2026.

**How each source was read**
- **Read:** the page or document was read in full.
- **Summary:** only a search summary or an excerpt was seen, because the page refused automated access or was too long. Treat these figures as needing a check against the document itself.
- **Blocked:** the page refused automated access (HTTP 403 or a bot wall); the figure comes from another source listed beside it.

Manuals and specification sheets are cited by link only. They are the manufacturers' copyright, so they are not copied into this repository.

## Universal Audio / UREI 1176LN (Songsmith Analog Compressor)

| Source | Status | What it gives |
|---|---|---|
| [UA 1176LN user guide, part 1176-M01](https://media.uaudio.com/assetlibrary/1/1/1176ln_manual.pdf) | Read (for the original work; see `analog-compressor/docs/references.md`) | Attack 20 µs to 800 µs, release 50 ms to 1.1 s, ratios 4, 8, 12 and 20 to 1, soft knee, feedback design, the Q-bias calibration |
| [UA 1176LN manual, part 65-00046](https://medias.audiofanzine.com/files/urei-1176ln-manual-473204.pdf) | Read (as above) | Front panel, revision history, All Buttons, specifications |
| [Mason Audio, UREI 1176 DIY](https://www.masonaudio.org/diy/comp1176) | Read (as above) | One builder's measured ratios: 5.1, 8.2, 11.5 and 20.5 to 1. Not used as a reference figure: it is one hand-built unit. Recorded in issue #398. |

## Teletronix LA-2A and UREI LA-3A (Songsmith Optical Leveller)

| Source | Status | What it gives |
|---|---|---|
| [UA, Teletronix LA-2A Classic Leveling Amplifier](https://help.uaudio.com/hc/en-us/articles/206356233-Teletronix-LA-2A-Classic-Leveling-Amplifier) | Summary | Attack 10 ms average; about 60 ms to 50 % release; 0.5 to 5 s for complete release, depending on the reduction before |
| [UA, LA-2A Tube Compressor manual](https://help.uaudio.com/hc/en-us/articles/19378009641748-LA-2A-Tube-Compressor-Manual) | Summary | Compress about 3:1, Limit about infinity:1, both nonlinear and frequency dependent; release "1 to 15 seconds for the rest" (an older figure) |
| [UA blog, LA-2A collection tips](https://www.uaudio.com/blog/la-2a-collection-tips-tricks) | Summary | The T4 cell's response is programme and frequency dependent |
| [Sound On Sound, Warm Audio WA-2A review](https://www.soundonsound.com/reviews/warm-audio-wa-2a) | Summary | Compress about 4:1 with a soft knee; Limit "to all intents and purposes" infinity; the side chain is drawn from the input |
| [Wikipedia, LA-2A Leveling Amplifier](https://Www.Wikipedia.org/wiki/LA-2A_Leveling_Amplifier) | Summary | Peak Reduction sets the side chain's gain; the T4 is an electroluminescent panel and a photoresistor |
| [UREI, Model LA-3A Leveling Amplifier catalogue](https://www.steampoweredradio.com/pdf/urei/catalogs/UREI%20Model%20LA-3A%20Leveling%20Amplifier%20Catalog.pdf) | Summary | Attack less than 250 µs to 0.5 ms depending on programme; release 0.5 to 5 s depending on how long the reduction lasted |
| [UREI / UA LA-3A manual](https://www.barryrudolph.com/recall/manuals/urei_universal_audio_la-3a.pdf) | Summary | The same headings; values not legible in the text |
| [UA LA-3A manual, specifications](https://www.manualsdir.com/manuals/293297/universal-audio-la-3a.html?page=6) | As cited before #397 | Attack "1.5 ms or less" (the later reissue's figure; the catalogue's is used now) |

## Pultec EQP-1A, MEQ-5 and HLF-3C (Songsmith Passive EQ)

| Source | Status | What it gives |
|---|---|---|
| [Vintage King, EQP-1A presets and panel](https://vintageking.com/blog/presets-pultec-eqp-1a-program-equalizer/) | Summary | Low 20/30/60/100 Hz, boost 0 to 13.5 dB, attenuation 0 to 17.5 dB; high boost 3/4/5/8/10/12/16 kHz, 0 to 18 dB; Bandwidth 0 to 10, "0=sharp 10=wide"; high attenuation 5/10/20 kHz, 16 dB |
| [Sweetwater, Pultec scales](https://www.sweetwater.com/insync/?p=230213) | Summary | The panel's 0 to 10 marks are not decibels |
| [MusicRadar, Blast from the past: Pultec EQP-1A](https://www.musicradar.com/news/tech/blast-from-the-past-pultec-eqp-1a-640290) | Summary | Agrees with the panel values above |
| [Pulse Techniques, EQP-1A](https://www.pulsetechniques.com/products/tube-equalizers/eqp-1a/) | As cited before #397 | The manufacturer's current panel values |
| [KMR Audio, Pulse Techniques MEQ-5](https://www.kmraudio.com/pulse-techniques-meq-5.php) | Summary | High-mid peak 1.5, 2, 3, 4, 5 kHz, 0 to 8 dB |
| [Vintage King, Pultec MEQ-5](https://vintageking.com/pultec-meq-5-midrange-equalizer-standard-version) | Summary | Low-mid peak +10 dB at 200, 300, 500, 700 Hz and 1 kHz; dip -10 dB at eleven positions from 200 Hz to 7 kHz; high-mid +8 dB |
| [Vintage Digital, Pultec MEQ-5](https://vintagedigital.com.au/?p=173521) | Summary | Low-mid peak 0 to 10 dB |
| [Waves PuigTec MEQ-5 manual](https://www.manualsdir.com/manuals/222333/waves-puigtec-meq-5.html?page=10) | Summary | 10 dB high-mid in Waves' plugin (the hardware sources say 8 dB; the hardware is followed) |
| [KVR, UAD Pultec Passive EQ Collection](https://www.kvraudio.com/product/uad-pultec-passive-eq-collection-by-universal-audio/details) | Summary | HLF-3C low cut Off, 50, 80, 100, 150, 250, 500, 750, 1000, 1500, 2000 Hz, 12 dB per octave |
| [Reason Studios, HLF-3C](https://www.reasonstudios.com/shop/rack-extension/hlf-re-passive-highlow-filter/) | Summary | HLF-3C high cut 1.5, 2, 3, 4, 5, 6, 8, 10, 12, 15 kHz ("eleven" positions, counting Off) |
| [UA, Pultec Passive EQ Collection manual](https://help.uaudio.com/hc/en-us/articles/7183176266260-Pultec-Passive-EQ-Collection-Manual) | Blocked (403); summary seen | 12 dB per octave low and high cut |

## SSL G series bus compressor (Songsmith Bus Compressor)

| Source | Status | What it gives |
|---|---|---|
| [UA, SSL 4000 G Bus Compressor manual](https://help.uaudio.com/hc/en-us/articles/30847649785748-SSL-4000-G-Bus-Compressor-Manual) | Blocked (403); summary seen | Make-up 0 to +15 dB; Auto release; "as Ratio is decreased, the effective threshold is lowered" |
| [Waves, how to use an SSL bus compressor](https://www.waves.com/how-to-use-ssl-bus-compressor-classic-mix-glue) | Summary | Ratio 2, 4, 10 to 1; Threshold -15 to +15 dB; make-up -5 to +15 dB; Auto release follows the programme |
| [Sound On Sound, SSL XLogic G Series compressor](https://www.soundonsound.com/reviews/ssl-xlogic-g-series-compressor) | Summary | Attack 0.1, 0.3, 1, 3, 10, 30 ms; release 0.1, 0.3, 0.6, 1.2 s and Auto |
| [MusicRadar, UA SSL 4000 G Bus Compressor review](https://www.musicradar.com/reviews/universal-audio-ssl-4000-g-bus-compressor) | Summary | The same steps |
| [Bonedo, SSL G Comp test](https://www.bonedo.de/artikel/einzelansicht/ssl-g-comp-bus-compressor-test/2.html) | Summary | The 500 series module: Threshold ±20 dB; the detector is taken after a VCA, a feedback design |
| [Sound On Sound, compressor topology](https://www.soundonsound.com/sound-advice/compressor-topology) | Summary | The SSL G series bus compressor is a feedback design |
| [Sonicscoop, feedback vs feed-forward](https://sonicscoop.com/?p=80028) | Summary | The SSL bus compressor is feedback based |
| [Solid State Logic, 500 series G Comp user guide](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf) | As cited before #397 | The 500 series module |

## SSL 4000 E channel strip (Songsmith Analog Desk)

| Source | Status | What it gives |
|---|---|---|
| [Waves, SSL E-Channel and G-Channel user manual (archive.org text)](https://archive.org/stream/SSL_Channel_owners_manual/SSL_Channel_owners_manual_djvu.txt) | Read (OCR text) | HPF 16 to 350 Hz, 18 dB/oct, LPF 3 to 22 kHz, 12 dB/oct (-3 dB points); LF 30 to 450 Hz, ±16.5 dB shelf, ±18 dB bell; LMF 200 Hz to 2.5 kHz and HMF 600 Hz to 7 kHz, Q 0.1 to 3.5, ±15 dB at Q 0.1 to ±18 dB at Q 3.5; HF 1.5 to 16 kHz, ±18 dB bell, ±16.5 dB shelf; compressor ratio 1 to infinity, threshold +10 to -20 dB, attack automatic or 1 ms (F.ATK), release 0.1 to 4 s; expander/gate threshold -30 to +10 dB, range 0 to 40 dB, release 0.1 to 4 s, no Hold; input trim ±18 dB; -18 dBFS = 0 dBu |
| [Universal Audio, SSL 4000 E Channel Strip manual](https://help.uaudio.com/hc/en-us/articles/30847477384212-SSL-4000-E-Channel-Strip-Manual) | Blocked (403) | Not used |
| [Solid State Logic, Revival 4000](https://solidstatelogic.com/revival4000) | Summary | 242 "black" EQ: 18 dB/oct high-pass, 12 dB/oct low-pass; EQ ±18 dB (242), ±15 dB (02) |
| [Sound On Sound, SSL Revival 4000 review](https://www.soundonsound.com/reviews/ssl-revival-4000) | Summary | Gate 1:infinity, expander 1:2; fast attack switch |

## Waves L1 (Songsmith Maximiser)

| Source | Status | What it gives |
|---|---|---|
| [Waves L1 user guide](https://device.report/manual/533341) | Summary | Brick-wall look-ahead limiting; Threshold minus Out Ceiling is the level increase; Out Ceiling -0.5 to -0.3 dBFS recommended |
| [Sound On Sound, Waves L1](https://www.soundonsound.com/node/4924498) | Summary | Background |

The release range (0.01 to 1000 ms) and the 1.5 ms look-ahead come from the L1 manual as cited in `maximiser/README.md`; they could not be reconfirmed online on 29 November 2026.

## Circuit sources (HW-01, audio-plugins#404)

The published specifications leave much of each unit's behaviour unstated, and the plugins fill those gaps with Songsmith design choices. Simulating the circuits could replace some of those choices with figures derived from published schematics. This section lists what is freely available for that work and says, for each plugin, whether it is enough. Gathered on 1 December 2026.

**One status added for this section**
- **Located:** the document was found and its link checked, but it is a scanned drawing or an image, so its contents were not read here. A person has to read the values off it before any figure is derived from it.

Schematics, drawings and papers are cited by link only. Nothing is copied into this repository.

### Pultec EQP-1A, MEQ-5 and HLF-3C (Songsmith Passive EQ)

| Source | Status | What it gives |
|---|---|---|
| [Barrera, Lizarraga-Seijas and Font, "Modeling the Pultec EQP-1A with Wave Digital Filters", SMC 2024](https://smcnetwork.org/smc2024/papers/SMC2024_paper_id132.pdf) (CC BY 3.0) | Read | A wave digital filter model of the passive equalizer stage. The authors state that "the original schematics for the circuit of the EQP-1A are not publicly available". They built the circuit from the EQP-1R diagram, Gyraf's clone and the manual's curves, then adjusted "the value of some components" until LTspice matched measurements of the 2019 reissue published by Sound On Sound. They report the result as visually identical but not numerically compared. The input and output resistors were removed, and the valve make-up stage and the transformers are out of scope. They state an insertion loss of 16 dB. |
| [ABSounds, EQP-WDF-1A (GitHub)](https://github.com/ABSounds/EQP1A-WDF) (GPL-3.0) | Read (README only) | The paper's code: LTspice netlists, the Python prototype and a JUCE plug-in. The README notes "some adjustments in the values of the elements". **GPL code: read it for the topology, but copy nothing into Songsmith.** |
| [Gyraf, Do-A-Pultec](https://gyraf.dk/gy_pd/pultec/pultec.htm) | Read (page) | A reverse-engineered EQP-1A filter schematic ([image](https://gyraf.dk/gy_pd/pultec/pultech.gif)) and the MEQ-5 filter sections ([image](https://gyraf.dk/gy_pd/pultec/meq5.gif)). The page says: "the transformer data are guesswork and dc-resistances". The MEQ-5 was never built ("I have'nt built a prototype yet"). |
| [Gyraf EQP-1A schematic image](https://gyraf.dk/gy_pd/pultec/pultech.gif), [MEQ-5 image](https://gyraf.dk/gy_pd/pultec/meq5.gif) | Located; the MEQ-5 image Read (audio-plugins#416) | Component values are on the drawings. The MEQ-5 drawing is the reverse-engineered filter sections only (a tapped coil per band and capacitor banks); its author never built it, and builders report the real unit differs, so no MEQ-5 curve is derived from it. |
| [Gyraf, Pultec HLF3 (PDF)](http://www.gyraf.dk/schematics/Pultec_HLF3.pdf) | Read (audio-plugins#416; the PDF is two scanned pages) | The Pulse Techniques HLF-3C data sheet (constant K, 500 to 600 ohms, insertion loss zero, attenuation curves for both controls) and the manufacturer's hand-drawn schematic with every position's capacitors and coils: see `docs/hardware-reference/circuits/hlf3c`. Handwritten; read by Claude, not a person. |
| [RecPro Audio, DIY Pultec EQP-1A](https://recproaudio.com/diy_pro_audio/pultec_eqp1a.htm) | Read (page) | A build "from the original Pulse Techniques Pultec schematic", with a [schematic](https://recproaudio.com/diy_pro_audio/diy_files/eqp_1a/eqp-1a_schem.jpg), a [filter schematic](https://recproaudio.com/diy_pro_audio/diy_files/eqp_1a/eqp1a_filter_schematic.jpg) and a parts list (all Located). It uses a Cinemag CML-150T replacement inductor, so its inductor is not the original. |
| [Pultec EQP-1A user manual (The History of Recording)](https://www.thehistoryofrecording.com/Manuals/Pultec/Pultec_EQP-1A_Manual.pdf) | Located (cited by the SMC paper) | The original response curves for each control. |
| [Sound On Sound, Pulse Techniques EQP-1A review](https://www.soundonsound.com/reviews/pulse-techniques-eqp-1a) | Summary | Measured curves of the 2019 reissue: the reference the SMC model was fitted to. |
| [GroupDIY, Pultec HLF-3C](https://groupdiy.com/threads/pultec-hlf-3c.63499) | Summary | Links a Gyraf HLF-3C schematic. Not a resonant filter: capacitors at the low end, a tapped inductor and capacitors at the high end. The original multi-tapped inductors (VTA1430, VTA1421) are no longer sold. |
| [GroupDIY, MEQ mid-range EQ Pultec style](https://groupdiy.com/threads/meq-mid-range-eq-pultec-style-was-meq500.27964) | Summary | Builders report MEQ-5 filter schematics that differ from both the circuit board and Gyraf's drawing. |

### Teletronix LA-2A (Songsmith Optical Leveller)

| Source | Status | What it gives |
|---|---|---|
| [LA-2A manual, block diagram and circuit description (ManualsOnline)](https://manualsonline.com/manuals/mfg/inova/la2a.html?p=13), pages 13 to 16 | Read (OCR text; the drawings are scrambled) | Valves: 12AX7 and 6AQ5 in the side chain; 12AX7 and 12BH7 in the output stage. Values are legible on the figures but cannot be placed reliably. The side chain is described both ways. Page 13: "the signal is fed into both the side-chain circuit and the gain reduction circuit". Page 16: "The LA-2A is a feed-back style compressor" and "the signal that is used to drive the side-chain circuit is affected by the gain reduced signal". On the T4: "it releases quickly (40-80 milliseconds) to approximately half of its off resistance" and "The remainder of its release can take place over as much as several seconds". On the side chain's filter: "A pre-emphasis circuit is provided on the output of the 12AX7", "usually set to a flat frequency response". The manual is titled "Inova LA-2A", so check that it describes the original. |
| [Teletronix LA-2A Leveling Amplifier manual, circa 1966](https://www.steampoweredradio.com/pdf/teletronix/Teletronix%20LA-2A%20Leveling%20Amplifier%20Circa%201966.pdf) | Read (OPT-20, [#409](https://github.com/tonygward/audio-plugins/issues/409)): the manual's text is extractable and the schematic (S-1014-1J) is a legible scan | The original manual and schematic. **It settles the side chain's feed point:** the tap sits between R6 (68 kΩ) and R7 (2.7 kΩ), inside the attenuator, so the side chain hears the input but the cell's own attenuation pulls it down. Also the rear "gain reduction frequency response" control (R37 with C12): flat, or up to about 10 dB more reduction at 15 kHz than below 1 kHz. Values and where they are on the drawing: [circuits/la2a](circuits/la2a/README.md). |
| [Universal Audio LA-2A manual (Barry Rudolph)](https://www.barryrudolph.com/recall/manuals/uaaudiola2.pdf) | Located (scanned) | The reissue manual, which includes the schematic. |
| [Najnudel, Müller, Hélie and Roze, "Power-balanced dynamic modeling of vactrols: application to a VTL5C3/2", DAFx 2023](https://www.dafx.de/paper-archive/2023/DAFx23_paper_50.pdf) (CC BY 4.0) | Read | A physical, passive model of a light-dependent resistor and its light source, with programme-dependent attack and release. Fitted to measurements of a real VTL5C3/2 and used to simulate "a simple optical compressor". It confirms that turn-on runs from "a few tens of microseconds" and turn-off to "a few hundreds of milliseconds", and that "the attack time decreases with the received light". It models a VTL5C3/2, not the T4's electroluminescent panel. |
| [Eichas et al., modelling an optocoupler-based dynamic range control circuit (HSU Hamburg)](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf) | Located (text not extractable here) | A grey-box model of an optocoupler compressor that names the T4 as the LA-2A's element. Which circuit it models has to be checked. |
| [Xvive VTL5C3/2 (Tubes and More listing)](https://www.tubesandmore.com/products/R-VTL5C32) | Summary | 3 ms rise, 50 ms decay, 6 kΩ on, 10 MΩ off: a stand-in for the T4, not the T4. |
| [Excelitas/PerkinElmer VTL5C series datasheet (qsl.net mirror)](https://www.qsl.net/wa1ion/vactrol/vactrol.pdf) | Located (text not extractable here) | Rise and decay curves and resistance against current, for each VTL5C part. |
| [Norman Koren, Improved vacuum tube models for SPICE](https://www.normankoren.com/Audio/Tubemodspice_article.html) | Read | Triode and pentode models with fitted parameters for the 12AX7 (MU 100, EX 1.4, KG1 1060, KP 600, KVB 300) and the 12AU7 (MU 21.5, EX 1.3, KG1 1180, KP 84, KVB 300). **No 12BH7 or 6AQ5.** Copyright Norman Koren, with no licence stated: use the published equations, and don't copy the model library. |
| [Simionato and Fasciani, state-space models of optical compressors (arXiv 2408.12549)](https://arxiv.org/abs/2408.12549) | Blocked (the PDF is too large to fetch) | A neural model validated on an LA-2A. Its data set could give measured attack and release curves; check its licence. |

### SSL G series bus compressor (Songsmith Bus Compressor)

| Source | Status | What it gives |
|---|---|---|
| [Gyraf, The SSL Clone](https://gyraf.dk/gy_pd/ssl/ssl.htm) | Read | A 2006 clone of the 4000 E mix-bus compressor. Quoted: "The fifth step on the release is an "Auto" setting, combining two release time constants (91k+6u8 and 750k+u47)", that is 91 kΩ with 6.8 µF (about 0.62 s) and 750 kΩ with 0.47 µF (about 0.35 s). Attack 0.1, 0.3, 1, 3, 10 and 30 ms; release 0.1, 0.3, 0.6, 1.2 s and Auto. A full-wave rectifier in two TL074 stages, with a 0.6 V diode drop as "The "real" threshold to be overcome before charging the attack/release caps". The original used a dbx 202XT VCA; the clone uses a THAT 2180 or 2181. Unlike the original, the clone shares one side chain between both channels. |
| [Gyraf clone schematic (PDF)](https://gyraf.dk/gy_pd/ssl/ssl.pdf), [82E26](https://gyraf.dk/gy_pd/ssl/ssl_82e26.gif) and [82E27](https://gyraf.dk/gy_pd/ssl/ssl_82e27.gif) reference drawings | Located | The full values, including the attack resistors and the release capacitors. |
| [KA Electronics, SSL schematics library](https://www.ka-electronics.com/images/SSL/ssl_drawings_index.htm) | Read (index) | SSL card drawings as PDFs, including 82E26 Quad Mix Amp and [82E27 Compressor Time Constants](https://www.ka-electronics.com/images/SSL/ssl_82E27.pdf) (Read, audio-plugins#410: two scanned pages, legible, the same values as Gyraf's redrawing; values read by Claude, not a person). No terms are stated: link only, nothing committed. |
| [GroupDIY, a question about the Auto release resistors](https://groupdiy.com/threads/jakobs-ssl-g-compressor-clone-project.62239/) | Summary | Asks whether the 91k and 750k in Gyraf's Auto network are swapped; no answer seen. **Answered (audio-plugins#410):** 82E27 shows the 91 kΩ across the 0.47 µF capacitor and the 750 kΩ across the 6.8 µF one, the two pairs in series, so Gyraf's "91k+6u8 and 750k+u47" has the pairing the wrong way round. |
| [THAT Corporation, 2180 series VCA](https://thatcorp.com/?p=580) | Read | Control law "± 6.1 mV/dB", exponential (decibel-linear) gain; THD 0.005 to 0.03 %, mostly second harmonic. [Datasheet](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf) with SPICE models (Located). The page carries an end-of-life notice for several THAT parts. |
| [Gu, Zhang, Juvela and Wu, "Solid State Bus-Comp" (arXiv 2504.04589, DAFx 2025)](https://arxiv.org/abs/2504.04589) | Read (abstract) | A 2528-hour data set of an SSL 500 G-Bus: 175 songs, 220 setting combinations. [Project page](https://www.yichenggu.com/SolidStateBusComp/). Measured hardware, so it could check the Auto release against a real unit; check the data set's licence. |

### SSL 4000 E channel strip (Songsmith Analog Desk)

| Source | Status | What it gives |
|---|---|---|
| [KA Electronics, SSL schematics library](https://www.ka-electronics.com/images/SSL/ssl_drawings_index.htm) | Read (index) | [82E10 Channel Dynamics](https://www.ka-electronics.com/images/SSL/ssl_82E10.pdf), [82E242 Channel Equalizer](https://www.ka-electronics.com/images/SSL/ssl_82E242.pdf) (the "black" EQ), its [ECO "with Boost/Cut, Freq and Q info"](https://www.ka-electronics.com/images/SSL/ssl_82E242_eco.pdf) and [82E02 Channel Equalizer](https://www.ka-electronics.com/images/SSL/ssl_82E02.pdf) (the "brown" EQ). **Read (audio-plugins#411, by Claude, not by a person):** all four PDFs are scanned images, legible. 82E10 is "Dynamics Section" T82010-71, redrawn 1984, and **82E242's ECO is a one-page SSL memo of 15 November 1985, plain text, with published figures** (below). No terms are stated: link only, nothing committed. |
| [SSL memo, "The 82E242 Rev. 4", 15 November 1985](https://www.ka-electronics.com/images/SSL/ssl_82E242_eco.pdf) | Read (audio-plugins#411) | The E-series black EQ, as published by SSL: **HF** +/-15 dB shelf, +/-18 dB bell, 1.5 to 20 kHz, bell Q 1.0 (reduced from about 1.7 in this revision; the 02 EQ is about 0.6). **HMF** +/-15 dB at the lowest Q and +/-18 dB at the highest, 600 Hz to 10 kHz, Q 0.5 to 4.5 variable. **LMF** the same amplitudes, 160 Hz to 2.2 kHz, Q 0.5 to 4.5. **LF** +/-15 dB shelf, +/-18 dB bell, 40 to 450 Hz, bell Q 1.7. Tolerances +/-1 dB, +/-10 % on frequency and +/-10 to 15 % on Q. Component changes: R6 and R44 5K1, R7 and R45 2K4, R81 33K, R87 7K5, R69 and R71 680R, RV1 and RV4 10K. **The Analog Desk follows Universal Audio's published ranges (Q 0.1 to 3.5, shelves +/-16.5 dB, LF 30 to 450 Hz, LMF 200 Hz to 2.5 kHz, HMF 600 Hz to 7 kHz, HF 1.5 to 16 kHz), which differ from the memo's (Q 0.5 to 4.5, shelves +/-15 dB, LF 40 to 450 Hz, LMF 160 Hz to 2.2 kHz, HMF 600 Hz to 10 kHz, HF 1.5 to 20 kHz).** |
| What the 82E10 dynamics drawing shows (audio-plugins#411, my reading, **not checked by a person**) | Read | A true-RMS detector (AD536J, "10 dB = 1 V"), a dbx 2151 gain cell, ratio and threshold on dual 10 kΩ pots, and a release pot of 250 kΩ log. **Compressor attack switch: FAST through R19 300 Ω, SLOW through R2 10 kΩ, into C5 3.3 µF, giving time constants of 1.0 ms and 33 ms.** The "AUTO" position (R45 100 Ω against R44 1 Ω for FAST, with transistor TR4) is in the gate and expander section, not the compressor. I found no separate automatic-attack circuit for the compressor, so the Desk's program-dependent attack (3 to 30 ms, a Songsmith law) is not derived from this drawing; its 30 ms ceiling is consistent with the 33 ms slow time constant. |
| [GroupDIY, SSL 4K channel dynamics](https://groupdiy.com/threads/ssl-4k-channel-dynamics-and-more-in-future-pcbs-kits-available.45348/page-6) | Read (partly) | Builders' redrawn channel compressor schematics ([ssl1.pdf](https://groupdiy.com/attachments/ssl1-pdf.63363/), [ssl2.pdf](https://groupdiy.com/attachments/ssl2-pdf.63364/), Located) and calibration notes: "TP2 SET -5VDC @ 1.55 RMS". No time constants in the text. |
| [GroupDIY, SSL 4000 EQ](https://groupdiy.com/threads/ssl-4000-eq.45484/page-13) | Read (last page) | Builders' notes only: pot laws and op-amps. |

### UREI 1176LN (Songsmith Analog Compressor; only if time allows)

| Source | Status | What it gives |
|---|---|---|
| [Gyraf 1176 Rev F schematic](https://www.gyraf.dk/gy_pd/1176/1176sch.gif) (via [Mason Audio](https://www.masonaudio.org/diy/comp1176)) | Read (audio-plugins#417; a clean 3440 by 1592 scan of United Recording Electronics Industries drawing R119147, 1176LN, 3-15-73, revisions to N) | The GR control amp (Q12 to Q15), the attack and release network (R76 470 Ω with C22 .022 µF, R77 "Attack" 25 kΩ, R78 "Release" 5 MΩ, R79 270 kΩ, C19 6.8 µF, C20 6.8 µF, C21 100 µF, R74 and R75 47 kΩ), the ratio buttons (R42 470 Ω, R43 560 Ω, R44 1.5 kΩ, R46 10 MΩ, R87 150 Ω) and the meter driver. Component values were read by Claude, not a person. It marks the pots "25K 1/2W" and "5M 1/2W" and gives no taper. |
| [UA 1176LN user guide](https://media.uaudio.com/assetlibrary/1/1/1176ln_manual.pdf) | Located (scanned) | The schematic pages could not be read here. |

No Rev A, 1176AE or Lindell schematic was found in this search. A second search (audio-plugins#417) found only builders asking for a readable Rev A drawing and a One Electron archive of Blue Line and 1176LN scans; the 1176AE and Lindell are modern products whose circuits are not published.

**What #417 could and could not do:** the Rev F drawing is legible, but it is the 1176LN, not a Rev A, 1176AE or Lindell, so it cannot confirm their offsets. It shows the pots' values but not their tapers, so the knob tapers stay a Songsmith choice (as `analog-compressor/docs/engine.md` says). Deriving the attack and release times from it needs the control amplifier and the timing capacitor identified first; that has not been done, so no `circuit` figure was added.

## Is it enough? (HW-01 steps 2 to 5)

| Step | Verdict | What a simulation can replace | What stays a guess |
|---|---|---|---|
| **2. Passive EQ** | **Yes, for the EQP-1A's passive network.** A published, open (CC BY) method already modelled it, fitted to measured curves of the reissue. | The boost-and-cut curve, which replaces "the low cut's corner sits 3 times above the boost corner" (`pultec-eq/docs/reference.md`); how the bands interact; the Bandwidth control's real shape, which replaces "Q 3 to 0.35" (`PassiveEngine.h`). | Inductor and transformer data ("guesswork and dc-resistances", Gyraf). The SMC model's component values were themselves adjusted to fit. The MEQ-5 has conflicting drawings and was never prototyped by Gyraf. The HLF-3C's tapped inductors are unknown beyond part numbers. The valve stage's colour: Koren covers the 12AX7 and 12AU7 it uses. **Derive figures from the drawings by reading their values, never by copying the GPL code.** |
| **3. Optical Leveller** | **Partly, and the feed point is now settled** (OPT-20: the 1966 schematic, read by Claude, not yet checked by a person). | The feed point: today the engine is feed-forward, and `optical-leveller/docs/engine.md` calls that "a simplification", while the manual says "feed-back style". The side chain's pre-emphasis response, from the schematic's values. A programme-dependent cell model from the DAFx 2023 method. | The T4 itself: no datasheet exists, only the VTL5C stand-ins and the manual's "40-80 milliseconds ... to approximately half". The 12BH7 and 6AQ5 have no free Koren parameters. Transformer saturation must be fitted. The Grey model's timing stays a Songsmith choice. |
| **4. Bus Compressor** | **Yes, if 82E27 is legible.** The Auto release network and the time-constant card are published. | Auto release: two RC constants (91 kΩ with 6.8 µF and 750 kΩ with 0.47 µF), replacing `autoFastSeconds`/`autoSlowSeconds`/`autoFullDb` in `BusEngine.h`. The detector's 0.6 V diode threshold sets the knee. | Which resistor goes with which capacitor (the GroupDIY question). The dbx 202's own colour: the THAT 2180 figures are a substitute. A real unit can be compared only through the Solid State Bus-Comp data set, if its licence allows. |
| **5. Analog Desk** | **Partly, and not built (audio-plugins#411).** The 82E10 dynamics and 82E242/82E02 EQ drawings are legible scans (read by Claude, not by a person), and SSL's own 1985 memo gives published EQ ranges. But the memo's Q and amplitude ranges differ from Universal Audio's published ones that the Desk follows, no separate compressor automatic-attack circuit was found, and deriving each band's width against its gain needs the 82E242 op-amp network simulated. | The automatic attack, replacing "3–30 ms" (`autoAttackFastestMs`/`autoAttackSlowestMs` in `DeskEngine.h`). Each EQ band's width against its gain, from the 82E242 ECO's "Boost/Cut, Freq and Q info". | Everything, until a person confirms the PDFs are legible scans with values. Console colour from the circuit would also need the VCA and op-amp models. |
| **Analog Compressor (optional)** | **Not for the offsets or tapers (#417).** | The 1176LN Rev F drawing is legible and its values are listed above, so a future attack and release derivation can start from them. | The Rev A, 1176AE and Lindell offsets (no schematic), and every knob taper (the drawing gives none). |

### What step 1 could not do

The drawings marked Located are scans or images. Their component values have to be read by a person before any `circuit` figure is derived. The follow-up issues say so, and none of them claims a figure is circuit-derived until its value is checked against the drawing.

Follow-up issues, one at a time: [PEQ-07 (#408)](https://github.com/tonygward/audio-plugins/issues/408), [OPT-20 (#409)](https://github.com/tonygward/audio-plugins/issues/409), [BUS-02 (#410)](https://github.com/tonygward/audio-plugins/issues/410), [DESK-01 (#411)](https://github.com/tonygward/audio-plugins/issues/411). The Analog Compressor check has no issue until a Rev A, 1176AE or Lindell schematic is found.
