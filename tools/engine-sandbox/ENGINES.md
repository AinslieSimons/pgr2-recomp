# The engines behind the pre-tuned cars

Which real engine each of PGR2's cars most likely has, against what the synth uses (`engines.js` CARS: layout, redline,
aspiration). **Written from what I know of the real cars, not from the game's files**: the game does not say. Confidence:
**high** the engine is as stated, **medium** it is the likely one but the car had several, **low** a guess. A mismatch
column says where the synth's layout differs from the real engine and is worth fixing.

Layout names: i4, i5, i6, v6, v8cross (cross-plane V8, a rumble), v8flat (flat-plane V8, a scream), v10, v12, flat4,
flat6, boxer4, rotary, single.

| Car (table name) | Real engine | Synth | Conf. | Mismatch |
|---|---|---|---|---|
| 340 Ferrari 340 | Lampredi 4.1-4.5 L V12 | v12 6500 NA | medium | |
| 550 Porsche 550 Spyder | Type 547 1.5 L DOHC flat-4 | flat4 7200 NA | high | |
| 911 Porsche 911 | air or water cooled flat-6 (era unknown) | flat6 7300 NA | medium | |
| 959 Porsche 959 | 2.85 L twin-turbo flat-6 | flat6 7600 turbo | high | |
| 966 Porsche 911 (996) | 3.4 L flat-6 | flat6 7300 NA | high | name is a typo for 996 |
| 996Turbo / 966Turbo | 3.6 L twin-turbo flat-6 | flat6 6750 turbo | high | |
| 2000GT Toyota 2000GT | 3M 2.0 L DOHC i6 | i6 7000 NA | high | |
| 300SL Mercedes 300 SL | M198 3.0 L i6 | i6 6600 NA | high | peaks near 5800 |
| 350Z Nissan 350Z | VQ35DE 3.5 L V6 | v6 6600 NA | high | |
| Aero8 Morgan Aero 8 | BMW 4.4 L V8 | v8cross 6500 NA | high | |
| Beetle VW Beetle | air-cooled flat-4 (or the 1998 water-cooled i4) | flat4 5200 NA | medium | if the new Beetle, i4 |
| BentleyGT Continental GT | 6.0 L W12 twin-turbo | v12 6200 turbo | high | W12 is three banks of four; v12 is close but not the same |
| Boxster Porsche Boxster | 2.5-3.2 L flat-6 | flat6 7200 NA | high | |
| CC_VBS | unknown (a made-up or code name) | v8cross 6500 NA | low | |
| CLK Mercedes CLK AMG | 5.4 L V8 (M113), NA; the DTM car was supercharged | v8cross 6500 NA | medium | |
| Camero / CameroZ28 | 5.7 L LS1 V8 | v8cross 6000-6500 NA | high | |
| CarreraGT Porsche Carrera GT | 5.7 L V10 | v10 8400 NA | high | |
| Caterham7 Caterham 7 | 1.6-2.0 L i4 (Rover K, Duratec) | i4 8000 NA | medium | |
| Cayenne Porsche Cayenne | Turbo 4.5 L twin-turbo V8 (S: NA) | v8cross 6500 turbo | medium | |
| Civic Honda Civic Type R | K20A 2.0 L i4 VTEC | i4 8200 NA | high | |
| ClioV6 Renault Clio V6 | 3.0 L 60 degree V6, redline about 6800-7200 | v6 7000 NA | high | fixed: redline 7000 |
| Cobra AC / Shelby Cobra | 289 or 427 V8 | v8cross 6500 NA | high | |
| Datsun_240Z Datsun 240Z | L24 2.4 L SOHC i6 | i6 7000 NA | high | |
| Delta Lancia Delta Integrale | 2.0 L turbo i4 | i4 6500 turbo | high | |
| E_Type Jaguar E-Type | XK 3.8-4.2 L i6 | i6 5800 NA | high | |
| Elise Lotus Elise | 111R, Toyota 2ZZ-GE 1.8 L VVTL-i (the top Elise of 2003) | i4 8500 NA | medium | decided: the model nearest the game's 2003 release, top of the range |
| Enzo Ferrari Enzo | F140 6.0 L V12 | v12 8200 NA | high | |
| Esprit Lotus Esprit V8 | 3.5 L twin-turbo V8 (flat-plane) | v8flat 7000 turbo | high | |
| Exige Lotus Exige | Series 2, Toyota 2ZZ-GE 1.8 L (the first, Rover K VHPD, was 2000-01) | i4 8500 NA | medium | decided as the Elise |
| F246 Ferrari Dino 246 | 2.4 L Dino V6 | v6 7600 NA | high | |
| F250 / F275 | Colombo 3.0 L / 3.3 L V12 | v12 7500-7600 NA | high | |
| F355 Ferrari F355 | 3.5 L flat-plane V8 | v8flat 8500 NA | high | |
| F360 / M / SP / ST | 3.6 L flat-plane V8 | v8flat 8700 NA | high | |
| F40 Ferrari F40 | 2.9 L twin-turbo V8 | v8cross 7750 turbo | medium | fixed: cross-plane, as Ferrari's V8s were until the F355 |
| GTO Ferrari 288 GTO | 2.8 L twin-turbo V8 | v8cross 7700 turbo | medium | fixed: cross-plane, as the F40 |
| F50 Ferrari F50 | 4.7 L 65 degree V12 | v12 8500 NA | high | |
| F512 Ferrari F512 M | 4.9 L flat-12 | flat12 7500 NA | high | fixed: a flat-12 layout |
| F550 / F575 | 5.5 L / 5.75 L V12 | v12 7700 NA | high | |
| Feroce | unknown | v8cross 7000 NA | low | |
| FocusRS Ford Focus RS | 2.0 L Duratec turbo i4 | i4 6500 turbo | high | |
| GT1 Porsche 911 GT1 | 3.2 L twin-turbo flat-6 | flat6 7200 turbo | high | |
| GT2 Porsche 911 GT2 | 3.6 L twin-turbo flat-6 | flat6 6750 turbo | high | |
| GT3 Porsche 911 GT3 | 3.6 L flat-6, 8200 | flat6 8200 NA | high | |
| GT40 Ford GT40 | 4.7 or 7.0 L V8 | v8cross 6500 NA | high | |
| GT40_2002 Ford GT concept | 5.4 L supercharged V8 | v8cross 6500 sc | high | |
| GTO_Twinturbo Mitsubishi GTO | 3.0 L twin-turbo V6 | v6 7000 turbo | high | |
| GolfR32 VW Golf R32 | 3.2 L VR6 (a narrow 15 degree V6) | v6 6600 NA | high | VR6 has its own rasp |
| Iceni Trident Iceni | 6.6 L Duramax turbo diesel V8 (about 4500 rpm) | v8diesel 4500 turbo | medium | fixed: a diesel layout and style |
| Integra Honda Integra Type R | B18C 1.8 L VTEC i4 | i4 8600 NA | high | |
| KZ1 | 125 cc water-cooled two-stroke single, about 13-15k | single2t 13500 NA | medium | fixed: fires every revolution, short exhaust |
| M12 Noble M12 | 2.5 L twin-turbo Duratec V6 | v6 6800 turbo | high | |
| M3 BMW M3 (E46) | S54 3.2 L i6 | i6 8000 NA | high | |
| ML55 Mercedes ML55 | 5.4 L V8 | v8cross 6000 NA | high | |
| MR2_S Toyota MR2 | 1.8 L i4 (2ZZ or 1ZZ) | i4 6800 NA | high | |
| Mazda_Roadster | 1.8 L i4 | i4 7000 NA | high | |
| Mini | Mini Cooper S (2002), 1.6 L supercharged i4 | i4 6800 sc | medium | decided: the model nearest the 2003 release, top of the range |
| Mustang / Mustang1970 | 4.6 L modular or 5.0 / 351 / Boss V8 | v8cross 6000-6500 NA | high | |
| NSX Honda NSX | C30A 3.0 L VTEC V6 | v6 8000 NA | high | |
| RS6 Audi RS6 | 4.2 L twin-turbo V8 | v8cross 6700 turbo | high | |
| RX7 Mazda RX-7 | 13B-REW twin-turbo rotary | rotary 8000 turbo | high | |
| RX8 Mazda RX-8 | 13B-MSP Renesis rotary | rotary 9000 NA | high | |
| S2000 Honda S2000 | F20C 2.0 L i4 | i4 8900 NA | high | |
| S4 Audi S4 | B6 (2003), 4.2 L V8 | v8cross 6800 NA | medium | decided: the model nearest the 2003 release (the B5 had a 2.7 L twin-turbo V6) |
| S7R Saleen S7R | 7.0 L V8 | v8cross 6500 NA | high | |
| SC430 Lexus SC 430 | 4.3 L V8 | v8cross 6400 NA | high | |
| SL55 Mercedes SL55 AMG | 5.4 L supercharged V8 | v8cross 6500 sc | high | |
| SSR Chevrolet SSR | 5.3 or 6.0 L LS V8 | v8cross 5800 NA | high | |
| SVT_Lightning Ford SVT Lightning | 5.4 L supercharged V8 | v8cross 5500 sc | high | |
| Seat_Leon Leon Cupra R | 1.8 L turbo i4 | i4 6500 turbo | high | |
| Skyline Nissan Skyline GT-R | RB26DETT twin-turbo i6 | i6 8000 turbo | high | |
| Speed12 TVR Speed 12 | 7.7 L V12 | v12 7500 NA | medium | |
| Spider | unknown (an Alfa or Fiat Spider?) | i4 7000 NA | low | |
| Stingray Corvette Stingray | small or big block V8 (era unknown) | v8cross 6000 NA | medium | |
| Stratos Lancia Stratos | Dino 2.4 L V6 | v6 7800 NA | high | |
| Supra Toyota Supra Turbo | 2JZ-GTE twin-turbo i6 | i6 6800 turbo | high | |
| TT Audi TT | 1.8 L turbo i4 | i4 6500 turbo | high | |
| TTV6 Audi TT V6 | 3.2 L VR6 | v6 6600 NA | high | |
| Tamora / Tuscan TVR | Speed Six 3.6 / 4.0 L i6 | i6 7500-7800 NA | high | |
| Transam Pontiac Trans Am | LS1 5.7 L V8 | v8cross 5500 NA | high | |
| VX220 / VX220Turbo | 2.2 L i4 / 2.0 L turbo i4 | i4 6500 | high | |
| Vanquish Aston Martin Vanquish | 5.9 L V12 | v12 7000 NA | high | |
| Viper / ViperGTS | 8.0 L V10 | v10 6000 NA | high | |
| WRX Subaru Impreza WRX | EJ20/EJ25 turbo boxer-4 | boxer4 7000 turbo | high | |
| X5 BMW X5 | 4.4 L V8 | v8cross 6500 NA | high | |
| XC90 Volvo XC90 | T6 2.9 L twin-turbo i6 | i6 5800 turbo | high | |
| XJ220 Jaguar XJ220 | 3.5 L twin-turbo V6 | v6 7200 turbo | high | |
| XKR Jaguar XKR | 4.2 L supercharged V8 | v8cross 6500 sc | high | |
| XLR Cadillac XLR | 4.6 L Northstar V8 | v8cross 6500 NA | high | |
| Z06 Corvette Z06 | LS6 5.7 L V8 | v8cross 6500 NA | high | |
| Z4 BMW Z4 | 2.5 / 3.0 L i6 | i6 7000 NA | high | |
| Zonda Pagani Zonda | 7.3 L AMG V12 | v12 7500 NA | high | |
| lancer Mitsubishi Lancer Evolution | 4G63 2.0 L turbo i4 | i4 7000 turbo | high | |
| default | fallback | i4 7000 NA | | |

## Still to decide

- **Bentley W12, VR6 (Golf R32 and TT V6)**: their own layouts if the sound is wrong (v12 and v6 are close).
- **Spider, CC_VBS, Feroce**: which car it is.
- S4, Mini, Elise and Exige are decided: the model nearest the game's 2003 release and top of its range.

Fixed and retuned (`node pretune.mjs`): F40, 288 GTO (cross-plane), F512 M (flat-12), Iceni (turbo diesel), KZ1 (two-stroke),
Clio V6 (redline 7000).
The game's files may say more (car names, power figures): that would settle the low-confidence rows.
