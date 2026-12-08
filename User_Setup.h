// =======================================================================================
// CONFIGURACIÓN PERSONALIZADA PARA PANTALLA ILI9341 + ESP32 (TEST PANTALLA ROJA)
// =======================================================================================

// ------ SELECCIÓN DEL DRIVER DE LA PANTALLA ------
#define ILI9341_DRIVER       // Activamos el driver para la pantalla ILI9341

// ------ CONFIGURACIÓN DE PINES (CONEXIÓN ESP32) ------
// Asegurate de que tus cables físicos vayan exactamente a estos pines del ESP32:
#define TFT_MISO 19          // Conectar al pin MISO / SDO de la pantalla (opcional)
#define TFT_MOSI 23          // Conectar al pin MOSI / SDI / SDA de la pantalla
#define TFT_SCLK 18          // Conectar al pin CLK / SCLK / SCK de la pantalla
#define TFT_CS   15          // Conectar al pin CS de la pantalla
#define TFT_DC    2          // Conectar al pin DC / RS / A0 de la pantalla
#define TFT_RST   4          // Conectar al pin RST / RESET de la pantalla

// ------ FUENTES DE TEXTO (Opcionales para la prueba, pero necesarias para la librería) ------
#define LOAD_GLCD   // Font 1. Original ASCII 8x8 font, needs ~1820 bytes in Flash
#define LOAD_FONT2  // Font 2. Small 16 pixel high font, needs ~3060 bytes in Flash
#define LOAD_FONT4  // Font 4. Medium 26 pixel high font, needs ~5848 bytes in Flash
#define LOAD_FONT6  // Font 6. Large 48 pixel font, needs ~2666 bytes in Flash
#define LOAD_FONT7  // Font 7. 7 segment 48 pixel font, needs ~2438 bytes in Flash
#define LOAD_FONT8  // Font 8. Large 75 pixel font, needs ~3256 bytes in Flash
#define LOAD_GFXFF  // FreeFonts. Include access to the 48 Adafruit_GFX free fonts

#define SMOOTH_FONT

// ------ VELOCIDAD DEL BUS SPI ------
// Seteamos la velocidad a 27MHz que es muy estable para pruebas con cables jumper
#define SPI_FREQUENCY  27000000
