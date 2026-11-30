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
