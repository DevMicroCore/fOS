#pragma once

#include <Arduino.h>

namespace FOSDefaultIndexes {

// Flash-only fallback for the public fOS store. The online index with the same
// format takes precedence, so new app releases do not require a firmware build.
static const char kAppStore[] PROGMEM = R"FOSIDX(FOS_APPSTORE_INDEX_V1
A	calculator	2.0.0	4.0.0	Calculator fScript	9682	calculator/2.0.0/calculator
F	calculator	2.0.0	README.md	825
F	calculator	2.0.0	app.json	253
F	calculator	2.0.0	layout.ui	2101
F	calculator	2.0.0	main.fapp	1954
F	calculator	2.0.0	main.fscript	4549
A	counter	1.0.0	4.0.0	fScript Counter	1359	counter/1.0.0/counter
F	counter	1.0.0	app.json	246
F	counter	1.0.0	layout.ui	338
F	counter	1.0.0	main.fapp	386
F	counter	1.0.0	main.fscript	389
A	drawing	1.0.0	4.0.0	fScript Zeichnen	2853	drawing/1.0.0/drawing
F	drawing	1.0.0	README.md	796
F	drawing	1.0.0	app.json	249
F	drawing	1.0.0	layout.ui	360
F	drawing	1.0.0	main.fapp	556
F	drawing	1.0.0	main.fscript	892
A	weather	2.0.0	4.0.0	Weather	16050	weather/2.0.0/weather
F	weather	2.0.0	app.json	254
F	weather	2.0.0	layout.ui	1350
F	weather	2.0.0	main.fapp	4953
F	weather	2.0.0	main.fscript	9493
A	photos	1.0.0	4.2.0	Photos	10940	photos/1.0.0/photos
F	photos	1.0.0	app.json	282
F	photos	1.0.0	layout.ui	3648
F	photos	1.0.0	main.fapp	2406
F	photos	1.0.0	main.fscript	4604
)FOSIDX";

}  // namespace FOSDefaultIndexes
