// Engine types for the synth, and a best guess at each car's engine.
// The car list is from general knowledge, not from the game's files: check it, and change the
// engine type or redline on the page. "guess" marks cars whose identity itself is unsure.

// Firing events over one 720-degree cycle: [crank angle, exhaust bank].
const even = (n, banks) => Array.from({ length: n }, (_, i) => [(720 / n) * i, banks[i % banks.length]]);
const at = (n, banks) => banks.map((b, i) => [(720 / n) * i, b]);

export const LAYOUTS = {
  single: { label: "Single", events: even(1, [0]), pipe: [3.2], pulse: 150 },
  i4:     { label: "Inline 4", events: even(4, [0]), pipe: [3.0], pulse: 170 },
  boxer4: { label: "Flat 4, unequal headers", events: at(4, [0, 0, 1, 1]), pipe: [2.9, 3.8], pulse: 190, lag: 2.2 },
  flat4:  { label: "Flat 4, equal headers", events: even(4, [0, 1]), pipe: [2.9, 3.05], pulse: 170 },
  i5:     { label: "Inline 5", events: even(5, [0]), pipe: [3.1], pulse: 165 },
  i6:     { label: "Inline 6", events: even(6, [0]), pipe: [3.2], pulse: 140 },
  v6:     { label: "V6", events: even(6, [0, 1]), pipe: [2.8, 3.1], pulse: 150 },
  flat6:  { label: "Flat 6", events: even(6, [0, 1]), pipe: [2.5, 2.7], pulse: 135 },
  v8cross:{ label: "V8, cross-plane", events: at(8, [0, 1, 1, 0, 1, 0, 0, 1]), pipe: [3.4, 3.9], pulse: 150, lag: 1.1 },
  v8flat: { label: "V8, flat-plane", events: even(8, [0, 1]), pipe: [2.4, 2.55], pulse: 130 },
  v10:    { label: "V10", events: even(10, [0, 1]), pipe: [2.5, 2.7], pulse: 115 },
  v12:    { label: "V12", events: even(12, [0, 1]), pipe: [2.3, 2.45], pulse: 95 },
  rotary: { label: "Twin rotor", events: even(4, [0]), pipe: [2.2], pulse: 220 },
  // added for the cars the first list had wrong or could not make
  flat12: { label: "Flat 12", events: even(12, [0, 1]), pipe: [2.2, 2.3], pulse: 90 },
  single2t: { label: "Single, two-stroke", events: even(2, [0]), pipe: [1.6], pulse: 105 },
  v8diesel: { label: "V8, turbo diesel", events: at(8, [0, 1, 1, 0, 1, 0, 0, 1]), pipe: [3.4, 3.9], pulse: 210, lag: 1.1 },
};

export const ASPIRATION = { na: "Naturally aspirated", turbo: "Turbo", sc: "Supercharged" };

// game name: [car, layout, redline rpm, aspiration, guess?]
export const CARS = {
  "2000GT": ["Toyota 2000GT", "i6", 7000, "na"], "300SL": ["Mercedes 300 SL", "i6", 6600, "na"],
  "340": ["Ferrari 340", "v12", 6500, "na", 1], "350Z": ["Nissan 350Z", "v6", 6600, "na"],
  "550": ["Porsche 550 Spyder", "flat4", 7200, "na", 1], "911": ["Porsche 911", "flat6", 7300, "na", 1],
  "959": ["Porsche 959", "flat6", 7600, "turbo"], "966": ["Porsche 911 (996)", "flat6", 7300, "na", 1],
  "966Turbo": ["Porsche 996 Turbo", "flat6", 6750, "turbo", 1],
  "996Turbo": ["Porsche 996 Turbo", "flat6", 6750, "turbo"], "Aero8": ["Morgan Aero 8", "v8cross", 6500, "na"],
  "Beetle": ["VW Beetle", "flat4", 5200, "na", 1], "BentleyGT": ["Bentley Continental GT (W12)", "v12", 6200, "turbo"],
  "Boxster": ["Porsche Boxster", "flat6", 7200, "na"], "CC_VBS": ["CC_VBS", "v8cross", 6500, "na", 1],
  "CLK": ["Mercedes CLK AMG", "v8cross", 6500, "na", 1], "Camero": ["Chevrolet Camaro", "v8cross", 6000, "na"],
  "CameroZ28": ["Chevrolet Camaro Z28", "v8cross", 6500, "na"], "CarreraGT": ["Porsche Carrera GT", "v10", 8400, "na"],
  "Caterham7": ["Caterham 7", "i4", 8000, "na"], "Cayenne": ["Porsche Cayenne", "v8cross", 6500, "turbo", 1],
  "Civic": ["Honda Civic Type R", "i4", 8200, "na"], "ClioV6": ["Renault Clio V6", "v6", 7000, "na"],
  "Cobra": ["AC / Shelby Cobra", "v8cross", 6500, "na"], "Datsun_240Z": ["Datsun 240Z", "i6", 7000, "na"],
  "Delta": ["Lancia Delta Integrale", "i4", 6500, "turbo"], "E_Type": ["Jaguar E-Type", "i6", 5800, "na", 1],
  "Elise": ["Lotus Elise 111R (Toyota 2ZZ-GE)", "i4", 8500, "na"], "Enzo": ["Ferrari Enzo", "v12", 8200, "na"],
  "Esprit": ["Lotus Esprit V8", "v8flat", 7000, "turbo", 1], "Exige": ["Lotus Exige S2 (Toyota 2ZZ-GE)", "i4", 8500, "na"],
  "F246": ["Ferrari Dino 246", "v6", 7600, "na"], "F250": ["Ferrari 250", "v12", 7500, "na", 1],
  "F275": ["Ferrari 275", "v12", 7600, "na"], "F355": ["Ferrari F355", "v8flat", 8500, "na"],
  "F360": ["Ferrari 360", "v8flat", 8700, "na"], "F360M": ["Ferrari 360 Modena", "v8flat", 8700, "na"],
  "F360SP": ["Ferrari 360 Spider", "v8flat", 8700, "na"], "F360ST": ["Ferrari 360 Stradale", "v8flat", 8700, "na"],
  "F40": ["Ferrari F40", "v8cross", 7750, "turbo"], "F50": ["Ferrari F50", "v12", 8500, "na"],
  "F512": ["Ferrari F512 M", "flat12", 7500, "na"], "F550": ["Ferrari 550", "v12", 7700, "na"],
  "F575": ["Ferrari 575M", "v12", 7700, "na"], "Feroce": ["Feroce", "v8cross", 7000, "na", 1],
  "FocusRS": ["Ford Focus RS", "i4", 6500, "turbo"], "GT1": ["Porsche 911 GT1", "flat6", 7200, "turbo", 1],
  "GT3": ["Porsche 911 GT3", "flat6", 8200, "na"], "GT40": ["Ford GT40", "v8cross", 6500, "na"],
  "GT40_2002": ["Ford GT (2002 concept)", "v8cross", 6500, "sc"], "GTO": ["Ferrari 288 GTO", "v8cross", 7700, "turbo", 1],
  "GTO_Twinturbo": ["Mitsubishi GTO Twin Turbo", "v6", 7000, "turbo"], "GolfR32": ["VW Golf R32", "v6", 6600, "na"],
  "Iceni": ["Trident Iceni (6.6 L turbo diesel V8)", "v8diesel", 4500, "turbo", 1], "Integra": ["Honda Integra Type R", "i4", 8600, "na"],
  "KZ1": ["KZ1 (125 cc two-stroke kart)", "single2t", 13500, "na", 1], "M12": ["Noble M12", "v6", 6800, "turbo"],
  "M3": ["BMW M3 (E46)", "i6", 8000, "na", 1], "ML55": ["Mercedes ML55 AMG", "v8cross", 6000, "na"],
  "MR2_S": ["Toyota MR2", "i4", 6800, "na"], "Mazda_Roadster": ["Mazda Roadster", "i4", 7000, "na"],
  "Mini": ["Mini Cooper S (2002, supercharged)", "i4", 6800, "sc"], "Mustang": ["Ford Mustang", "v8cross", 6500, "na", 1],
  "Mustang1970": ["Ford Mustang (1970)", "v8cross", 6000, "na"], "NSX": ["Honda NSX", "v6", 8000, "na"],
  "RS6": ["Audi RS6", "v8cross", 6700, "turbo"], "RX7": ["Mazda RX-7", "rotary", 8000, "turbo"],
  "RX8": ["Mazda RX-8", "rotary", 9000, "na"], "S2000": ["Honda S2000", "i4", 8900, "na"],
  "S4": ["Audi S4 (B6, 4.2 L V8)", "v8cross", 6800, "na"], "S7R": ["Saleen S7R", "v8cross", 6500, "na"],
  "SC430": ["Lexus SC 430", "v8cross", 6400, "na"], "SL55": ["Mercedes SL55 AMG", "v8cross", 6500, "sc"],
  "SSR": ["Chevrolet SSR", "v8cross", 5800, "na"], "SVT_Lightning": ["Ford SVT Lightning", "v8cross", 5500, "sc"],
  "Seat_Leon": ["SEAT Leon Cupra R", "i4", 6500, "turbo", 1], "Skyline": ["Nissan Skyline GT-R", "i6", 8000, "turbo"],
  "Speed12": ["TVR Speed 12", "v12", 7500, "na"], "Spider": ["Spider (make unknown)", "i4", 7000, "na", 1],
  "Stingray": ["Corvette Stingray", "v8cross", 6000, "na"], "Stratos": ["Lancia Stratos", "v6", 7800, "na"],
  "Supra": ["Toyota Supra Turbo", "i6", 6800, "turbo"], "TT": ["Audi TT", "i4", 6500, "turbo", 1],
  "TTV6": ["Audi TT V6", "v6", 6600, "na"], "Tamora": ["TVR Tamora", "i6", 7500, "na"],
  "Transam": ["Pontiac Trans Am", "v8cross", 5500, "na"], "Tuscan": ["TVR Tuscan", "i6", 7800, "na"],
  "VX220": ["Vauxhall VX220", "i4", 6500, "na"], "VX220Turbo": ["Vauxhall VX220 Turbo", "i4", 6500, "turbo"],
  "Vanquish": ["Aston Martin Vanquish", "v12", 7000, "na"], "Viper": ["Dodge Viper", "v10", 6000, "na"],
  "ViperGTS": ["Dodge Viper GTS", "v10", 6000, "na"], "WRX": ["Subaru Impreza WRX", "boxer4", 7000, "turbo"],
  "X5": ["BMW X5 V8", "v8cross", 6500, "na", 1], "XC90": ["Volvo XC90", "i6", 5800, "turbo", 1],
  "XJ220": ["Jaguar XJ220", "v6", 7200, "turbo"], "XKR": ["Jaguar XKR", "v8cross", 6500, "sc"],
  "XLR": ["Cadillac XLR", "v8cross", 6500, "na"], "Z06": ["Corvette Z06", "v8cross", 6500, "na"],
  "Z4": ["BMW Z4", "i6", 7000, "na"], "Zonda": ["Pagani Zonda", "v12", 7500, "na"],
  "default": ["Default (fallback sound)", "i4", 7000, "na", 1], "gt2": ["Porsche 911 GT2", "flat6", 6750, "turbo"],
  "lancer": ["Mitsubishi Lancer Evolution", "i4", 7000, "turbo"],
};
