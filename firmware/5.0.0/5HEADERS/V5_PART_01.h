#include <Arduino.h>
#if !defined(ESP_ARDUINO_VERSION_MAJOR) || ESP_ARDUINO_VERSION_MAJOR < 3
#error "This firmware requires Arduino-ESP32 core 3.x (RMT TX driver API)."
#endif
#include <atomic>
#include <driver/gpio.h>
#include "soc/gpio_struct.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
volatile uint32_t g_loopBeatMs = 0;
volatile bool g_loopWatchdogTrip = false;
#include <Arduino.h>
struct FaImg { const uint8_t *data; uint8_t w; uint8_t h; };
const uint8_t FA_DIGIT_W = 6;
static const uint8_t FA_DIGITS[10][16] PROGMEM = {
{0,112,112,136,136,152,152,168,168,200,200,136,136,112,112,0},
{0,32,32,96,96,32,32,32,32,32,32,32,32,112,112,0},
{0,112,112,136,136,8,8,16,16,32,32,64,64,248,248,0},
{0,240,240,8,8,8,8,112,112,8,8,8,8,240,240,0},
{0,16,16,48,48,80,80,144,144,248,248,16,16,16,16,0},
{0,248,248,128,128,240,240,8,8,8,8,136,136,112,112,0},
{0,48,48,64,64,128,128,240,240,136,136,136,136,112,112,0},
{0,248,248,8,8,16,16,32,32,64,64,64,64,64,64,0},
{0,112,112,136,136,136,136,112,112,136,136,136,136,112,112,0},
{0,112,112,136,136,136,136,120,120,8,8,16,16,96,96,0}
};
static FaImg FA_C_STEP = { nullptr, 33, 16 };
static FaImg FA_C_TIMES = { nullptr, 24, 16 };
static FaImg FA_C_ULTRA = { nullptr, 30, 16 };
static FaImg FA_H_CANCEL = { nullptr, 19, 16 };
static FaImg FA_H_RESUME = { nullptr, 27, 16 };
static FaImg FA_L_CLOSED = { nullptr, 27, 16 };
static FaImg FA_L_INJ = { nullptr, 40, 16 };
static FaImg FA_L_PULSE = { nullptr, 28, 16 };
static FaImg FA_L_PUMP = { nullptr, 24, 16 };
static FaImg FA_L_REMAIN = { nullptr, 27, 16 };
static FaImg FA_L_RPM = { nullptr, 21, 16 };
static FaImg FA_M_ANYKEY = { nullptr, 42, 16 };
static FaImg FA_M_DONE = { nullptr, 27, 16 };
static FaImg FA_M_MEAS = { nullptr, 100, 16 };
static FaImg FA_M_PAUSE = { nullptr, 32, 16 };
static FaImg FA_M_SETTINGS = { nullptr, 47, 16 };
static FaImg FA_M_STOPPED = { nullptr, 60, 16 };
static FaImg FA_R_BAD = { nullptr, 30, 16 };
static FaImg FA_R_OK = { nullptr, 28, 16 };
static FaImg FA_R_OPEN = { nullptr, 26, 16 };
static FaImg FA_R_SHORT = { nullptr, 65, 16 };
static FaImg FA_S_BACK = { nullptr, 44, 16 };
static FaImg FA_S_CYL = { nullptr, 69, 16 };
static FaImg FA_S_TIME = { nullptr, 27, 16 };
static FaImg FA_T_CLEAN = { nullptr, 46, 16 };
static FaImg FA_T_FULL = { nullptr, 55, 16 };
static FaImg FA_T_LEAK = { nullptr, 32, 16 };
static FaImg FA_T_MANUAL = { nullptr, 34, 16 };
static FaImg FA_T_RES = { nullptr, 45, 16 };
static FaImg FA_T_SINGLE = { nullptr, 22, 16 };
static FaImg FA_V_ON = { nullptr, 35, 16 };
static FaImg FA_W_CHECK = { nullptr, 40, 16 };
static FaImg FA_W_START = { nullptr, 32, 16 };
static FaImg FA_W_VENT = { nullptr, 47, 16 };
static FaImg NB_PUMPCTL = { nullptr, 60, 16 };
static FaImg NB_OFF = { nullptr, 41, 16 };
static FaImg NB_FACTORY = { nullptr, 90, 16 };
static FaImg NB_CLRQ = { nullptr, 128, 16 };
static FaImg NB_HOLD = { nullptr, 74, 16 };
static FaImg NB_CLRD = { nullptr, 41, 16 };
static FaImg FA_T_COIL = { nullptr, 128, 16 };
static FaImg NC_STAB = { nullptr, 39, 16 };
static FaImg NC_W_DOWN = { nullptr, 100, 16 };
static FaImg NC_W_DOWN2 = { nullptr, 114, 16 };
static FaImg NC_ALM_DEAD = { nullptr, 124, 16 };
static FaImg NC_W_RANGE = { nullptr, 107, 16 };
static FaImg NC_W_NOCAL = { nullptr, 71, 16 };
static FaImg NC_QCHK = { nullptr, 53, 16 };
static FaImg NC_P_TARGET = { nullptr, 28, 16 };
static FaImg NC_P_GAUGE = { nullptr, 20, 16 };
static FaImg NC_RECAL = { nullptr, 124, 16 };
static FaImg NC_PASS = { nullptr, 29, 16 };
static FaImg NC_FAIL = { nullptr, 14, 16 };
static FaImg NC_P1 = { nullptr, 54, 16 };
static FaImg NC_P2 = { nullptr, 53, 16 };
static FaImg NC_DROP = { nullptr, 57, 16 };
static FaImg NC_PAUSED = { nullptr, 74, 16 };
static FaImg NC_CALMENU = { nullptr, 97, 16 };
static FaImg NC_STEPN = { nullptr, 33, 16 };
static FaImg UM_C_DUTY = { nullptr, 25, 16 };
static FaImg UM_C_EXIT = { nullptr, 30, 16 };
static FaImg UM_C_SAVED = { nullptr, 53, 16 };
static FaImg UM_C_TITLE = { nullptr, 67, 16 };
static FaImg UM_M_BACK = { nullptr, 44, 16 };
static FaImg UM_M_MEAS = { nullptr, 59, 16 };
static FaImg UM_M_OK = { nullptr, 24, 16 };
static FaImg UM_M_WAIT = { nullptr, 35, 16 };
static FaImg UM_TITLE = { nullptr, 107, 16 };
static FaImg UM_N_ASK = { nullptr, 65, 16 };
static FaImg UM_N_END = { nullptr, 27, 16 };
static FaImg UM_N_FLOW1 = { nullptr, 32, 16 };
static FaImg UM_N_FLOW2 = { nullptr, 33, 16 };
static FaImg UM_N_FLOW3 = { nullptr, 33, 16 };
static FaImg UM_N_LEAK = { nullptr, 62, 16 };
static FaImg UM_N_NORMAL = { nullptr, 102, 16 };
static FaImg UM_N_R1 = { nullptr, 56, 16 };
static FaImg UM_N_R2 = { nullptr, 56, 16 };
static FaImg UM_N_R3 = { nullptr, 56, 16 };
static FaImg UM_N_RW_A = { nullptr, 98, 16 };
static FaImg UM_N_RW_B = { nullptr, 98, 16 };
static FaImg UM_N_VALVE = { nullptr, 24, 16 };
static FaImg UM_N_WASH_A = { nullptr, 35, 16 };
static FaImg UM_N_WASH_B = { nullptr, 30, 16 };
struct Btn   { uint8_t pin; bool state; uint32_t t; };
struct Step  { uint16_t rpm; uint16_t pulse; };
const uint8_t  CAL_MAXPTS   = 100;
const uint8_t  CAL_MAXSTEPS = 100;
const uint8_t  CAL_PAGE     = 8;

static const char FA_BITMAP_PACKED[] PROGMEM = "VQAAB0AAQcAAS8cAMP88z+AGAHzB4b+PAH//gf8AQAGt/wFQA4AAQB8CMRz8BDgEyeAAAOIAAP/mAADkPADgfP/m5n/+/n/+fvgBwQGQAA1gAEAYYOsA4AA3DABx5xhh/8zvmGH/79hh///H2AOAAcAfP4AfgB4AHgP+CtD6ACIQACEOfMAfPP/AP//AH//AB6sAAAcweAMOAQLAA/2AADiIwDwzjMC/fHuOwH/7ADG84BACAA8ADwACDTA8AAz/AHzm7MB///9QADIJpwAPAAMGFHDAAED7D4QAQBwEJgAA/84OJgBwDgAG/wb4xwZ2Bv///wf2Bn//B+YO/xwADgB9+AB8nwBx4ABwBI8AAET6ADBuADsMbgAHbP9uYGP/7+Bj/2fn4GcWYBCwYDwDz/4ACyBhgHBjxn8///4///4GCLAKcZoADggfowOcFLAAcAf93AAyAefcwGH/f9/Acb+PwH8iIPABkCVyAA8iuXBgBvh/cAb8cAZ94A6Q0A5wDlAADwhkBh/SBnz+AFJgABAAGAZw/gZwHAY4AD8ADP/mGAM/AB///H8D/4B///gDKqG7AAcDgOAAPgPSOEgFbwzjDPAcCtAANAwAMP8BnBwAMdzcwPtx3wzwz8/AP4AfAMAfAMAc/wAIGbk/A/AAIADACiAAxNFwAMccQQDGgADGB4DPA4ACcQDAGqDAD7+AAceAcYAAwOD/AGAHBzDPw3H9zAJg4BxgYYf//+3DcfzBhn/A/xxgd4f/z4N3//zBjn+AHeB/tw4AAy8QAfwOgn49MA9C+AAB+DAiD7OhARW/AA8gtwLQYBwg8f/wBgH58cBx+d/z5nD/8yGQ4/6VDy9SDxDwD0DBAA8E2BsSLNAAWoAGAFGMIP9uMAb4AGDufP/H+cx/7////wf8P4cAUT0pAA8ADwAOvQIiYggAAwIAYBD/GAAHj4AwABj/AYAN344AwBz/3YMPz58x4B///4OP/7//4H+//wP//x//ESF4AQATkAACSkIBEgAPDbcM0f4ANSAADgHgIG7/Afhg7hg4f+7fH/A/jh8FMDgAZwQB8BcQDK8AEwAw/TMAOwwzAGAeMw87YD/zCXAAMCERADXUGX8mxHALQHAOkHAP/4A8d4+APH/Pvi9w/4Bv//8B4n+4WlUADxZ5mAADAIE4WwHYAIIB8ACFwACD/cwAgjMAPMBw4P8B2B4DAH7O+P9gAdn/OwBu/v//8DGf//sAfP/8f+Bxn//zABEYOMAyoCaR+DdEJy8ADtpkU/gVYQD8FUFA+O4AUUHADhXg4OBO/wAgQAzgDgBg3+ZscG5gDhDwZxgbsABRZQYHwBExHDUAD6AbqgKhG7I7AgCOMACABvtzACNwDgAMB3H/nwAHGM5nbAPfcZ8wBx8qMAdx9//wBwfg/B53/0HwAzEjZRqjI38ADxBItP4ANAg4AIADuMD/AGG58MBhv/C/wGOf8MB/I4A+kDWyBiYADwAJgDYyAFAG+gOQHBFQwBg+NuZvZs7YPzWA//gLkMAAUBIDLiMKjxlfK9E0AG8CEANAE4AEMDWi/wYYEAQEjAAG/wgQBGWMAAKI/xgMSQQB/PgP/gXgQfjwB+P/cG1ALyNgaABif8wAYsE/Bg8AD16EWzEdgAHn/zbmMf///nHfYGjQBTAQnwAPAAgHAEBBuwDjaXA244AEgOONgASQzwAEoQS/AA8YbABZHcIYIAnRGPhyQP+HGdhgcGPPmf/48H//75//8Gc//88AUJGkAB8AUqSKn4gGwB2hCDAOSiAA/wHjmGP/+GG/wfhzQJUPHo8AREWTGOD/AAHM2fDAMf+/+/DAcf/5AJDA+wBxavAH74AfAKMHjgQPAA8ACQwFgOb/bDDmcf/8OP72AEAw/jzwccAeABcD78YN4M8DH0maLOD9ICWQcGRwAAZ+//gztnD8P/5g/XwAMBhwAH/74GcAH+Ni7zfjA/QAUnX+AFLuAFKOAIBxUHeOAOBw4M5x+HBwd875+HAA7v/8b5B3zn/4byAAHDBusEBuQ0avAA4sMQB0AsIwQ6D8AHQBcwYnACBBgP4A8AOAYOPOADC7xmFVMP4MMJ1y/DMMcFXwSVAP4QNQMSATB88M4ABwAHDwAA8AC8BUoABap3CHcABQEzAMcPtjP5rw+PMHAGO5/HYgAFL4AGdCIn4GDdEAPA3fAA+Z5QXxixCmPFIDDyKhALQ+ALYgswMwALJIwBzgCDDB/gCwEYA8HPwDHP8EDcYA3wAAfP/cHDMMDB3PmP//OYB/3/g7/vsP/URRgH/P4DOH/AfwALKPa42wMyYDcG+PAA8ADzKdgAAZIxTpQJ9RAPGHAQAHgA+V4AD1n25yPnMyAPG4zggyOOBwXoAA8ZwAXYBREDjgOKJQHQDy/ThlkBzgEMZ8xv/dhzOZjgYYYf+GBgzmGcd////9h//5/gYY4V//Bw7+GbBg+QDy/zvB/gf8fgD+bDnQQ4EH8Mjg8AaqwB/AAH4zgA9gdmFXgMBAAFVjPG8ADwAPA2ZAAK/8AD8ZFAHgAJB/RZsQEeCcsGjAVXDgALD7YZ4AgGDmAOCA3ACQiBDjHHAB0Q5j/27jPjmAP5uB/4f//uN//4AffxnBh//87z8akQEBQMaiMQAEJaEADwAPc3UxBw4wFuAfQAgABzCWMDQAUJYQDrhw3YNzcJXQW4d/4pAD/l8i+C8DAQEAWAAPAA8AD8fsAP8jNymIvskuMMhStB4VgGEx+UiAUS9wAcAhgAHmDGAoAgQQA0ACQib/iEkQAhQYkhD7AiQA8AxCJkiJ/wgOIhkSCA5E/gDwGD/J//4H87/c7/wH8/8QEBPuB5wTB0gfiggAqEJpG8COIgAPFbEaAHAKYd4ARQeAcwHAcHGB/8AHB3GNzGGHu3H9T1B3/PxPQQwGfEAMDHw/AA807jJSOnKiAMICUAQAxQJnBwAQYNuEAQDAAmCXwAOA+XAb8AGRHzNgwYz/MMYAM5mYB2D+s/Dh/HD+DD/5HfgAwv/98ADEBKBG0fghgJSAhzEMD4AP40eYCH7skHgSQhAIDB+AAA8AD1UrlRQA4gnwH7Qg6ADrXQAA5w4DAAMAA/sBhgDjIEAAeANfAcGBhjgBcDimcP8wfDM74YCDfO/gBzm5X+DwbDv/+/GBh3/gw//9vwDhfDPx94Ge3z/Aw/+fBQEQcK5QMQ4AxwXxAkDQF74V4PxA/jmAAdEDDhyQAADwD0FvrwAPAA8wG/oc/4CWJvEBgA6xAPlUEZEA9BjtYIBTQsEDYn8YAYHxvHwIjbD5yDwAGfDNgfH+fv8MGPmAjBjdmOUOHNCBrmCdgIHP/7f/+Y+3MIO/APb7GY8OQI7RAYAIQkXCRXINgA5yGfwmgUXRAPNGj4gADwAPAAlEBLJ7gAzS7oIMwMAA1+5wANiRMADSwv4A1AnAAzA/AM7bADwA0HAeAbF/AP/PwH4ZzO4wP/8NzAMwOAzBwP92H//v+DcN/P8DsDAM/4A+H///x/A+DPwDMN82DP4AGBVRDBy6MQAwPgAB8IwM8QynPgA/DUAVw+AFsA8Aeg8ADwAPDZMAAg1AAIQFgOwtMgvAIDAAke7gPHswAwwDfjm7MAuyL3Y///ALYj7Q0AsSAHehCsIhYgpyIPgADwAPAALYBBQbIwPVw4DdABgA/+PwPnDO2Bhw/3A/8P/4OH/g63fgxdGAS2EHgMAOZoIAwB+1/wAPWNAAMP8EAAHxhwABsf/PwGHwz8Bw8Ubv8Of/ByAtowAOYIZBuwfgQ8EHAH4AIAP/gD5xwHP/wGsb/8A4UD9w7y8AD67IYlflAoLBEvSNMQNwtYHiAPh3CTAA+jXw7AYw+eDlIgDyHgBsBhjv/GABxwPAAANz/4AfDHwDGDzw/zDPmZtwxmNx78B/DHjkEPgw3/v//6Rgf8B+DfCfHn/n8DE00ADwP7vAYB/TP4OAFzNg/hfxIAAfPxgADwGENNB/gAACIEAV7wAPwyrUBQEAMOAAMED88PABrc4AMN85++Hw+5DgCz+HWtA/JoAFwAAPH3H/HAAMMBw4fDCPAHAD4J2/GvFsMgG0IJIAZEAAYoBgAGHB74HwAY4A0BnwAd+fcA3N2c8AcA3eK3Bjn3AMAGB/BxaP0j5+J1N4ueMjDwABcIgiczRzBABjQAAIBoBvgEAAOAbyAH8BQP858AYPcB3Nud/wB/xwHQaAB/ifcBz//+AUEC5RfIEAtcLDvwAP/hRkYAB2QNITAEMAcUawYxoBfAH7gfMAcAz8CBnz/wAGZ2x8GDn72wAHw4Af/wDwf/8C8mDzG8ZwYvifAA8rbwCb8IhRAJxesACVAYBAMP0MXlEMzYAMfMzvHBjxgJowj//MIR+8sQCSXTAUoAMv4FzTglxwwF10W28ADwAPEsIC+hJwBnojYAAGYeAWAMhnwADIZgJiC6EBkeoAwDNk0QcAwGOA8P/GMwAxnzG3Yf/MZmGB8eYbAP78IP9h//5/wf/b5juvEP/+AMGB/8fm8wAsIffjqgE/MAMAHzNBMxX4zwAPJowlYvoAR8cEgc/gBgB8t8Hhj64Agf8AQAGB/yChB1FHYr9/0QUAOAj/GAMAAZjgADH/mfMAcdn/AHEvmf8AP5XQH01gmNT0AA8JuH48kH84Afj/OHwYODB+H/D/dD4fwHAMOAA/P/3wAB/xA/8AD/KzqxC8UTVQYBgBg+/AAPwwvHDhzBzlMCJAcUrQvJDh//CANyFJcBWiUlMVDwAPFKMEkDtjH/DzUQCC7wSiAIDu6AgSAIL+gAYAgOcAYf+fMzbhjMbjgP9hv//+4f/+/zOAYx5wAIB/gEJQFtMLPn4d8AgE4TPQF1/Vb7QskLfC/DfRQPgAUUG+4FAOAODgTqAADP5BAGDmbHBuYH8CQjBnjrAAUQpDu5LPwbHDIAAPpdF3FACQCUADAHRFQPwA84txwAfAA4AC+zGEAHABx4AxgP/AB4M478MwzP/AYYP/7sMx/P/Ad4P/58M3/DXADkADBqI+OLQQeOOAfTUACwmwBdAuUACAACEY/wDmGADgDMbm3x/+/n/+tzEAxtADXwr1AE0RMTc/cAY/D85jwAf90ABDSuJKsgJKjQhZBRZUJ6klETOkSGCxGNKECkAE4AgYx/Ogt+AAGtrQOeC4cMP3gAGgapADyGkw/8+AAeOASAAk/wWABgiI8Mn4/wMExlgjLGSA/wQI+DBA8AIE30SQQkhIAbB/8Od/gAMKIUvQR4gX/8B+ACPD//e/7/v7gEAJcEAAIP0gCQNBgAAPwAALIM8r439bokLBQZQsvzgAD0HNGWHwAOCH4Asg2vjwHoAQgDMN8DgA/zgD4DOAAOY4/wAYA2ABwBzj/xwACMNnMMA+3+MOABjjZ4B+4/v+AGgA/8D87/6AB5MKUx8QE/Y8Pxd7FNAc9C1AADQMADABnBwA/zHc3MBx39/Av3HPz8A/gJhAAIHABI9nOAAxJXEAMEPQAP8GOAB5hnwMf3+Gfhx3ngAPPxChA8wCAA8AAyXibgBBBujc8wBwCQADBPA8wwB3fgY/AEAOO88NkIZkMQHAIrkADwT+GZAGEhHhAwBgBPV8BP8ADwAPnAAO+GQGDARuMCqRwH0IcmAB5m7MDM+QEWPPU4oAAHN/EFRGbwAPhAAPAAICAMlEagDECRGAvgDPAA+ADgabgQe/ODHxgA+cIZDA/xgB53x58+AP/z52xmbO2DH/7kqg4MO/MFH4cd42AMHvnwDCP8ALAVMRABnS2aEWM5QVh38AD/b+QIHaAGUMESIDBD+iAx//ABwEDDDjOwz/GA4MefM/Hj7/D//98//+fgcD//kAYLNTBEKb46Q/AA+gBvchcQbwIZEG8A4G+jgCBvN+Bv8G/wAPBvwSEQb3VE+xBvA8BvM+BvMGBvoBfAb/Bv8ADwAPatsABEmY+Qhgw6hzCAA3AYTeO0D4AGBgAxA3AfWGwlD5WrAMAYB//wDHDz4A8+Nu/2Zs7YB/gcf/9/4MO1JTYYef+Sf+DvkAwyfj8AtDgKMAiAEplz/PAA8ADz1/AMlX0OZUNQgA1CAAx34BjKoM8uAM8X8M9AwM8XNbAMYM8edsDPIBDPGtMwwjfgcM8fMM+A8B4AwmDP8JvwAPAAZ/AAAg/hHQBgYzNgf//gAAICDQz/Azb6MFgvM70QBC9eYj0eC0kObmdsD7Y/5fIGG+f//AIkTiHEgkAA8LkQECAIMw9gA0B9wAMfOAA51/85hx3f/4cwAwAF3wpRUABg==";
static uint8_t faPackedRaw[4690];
static uint8_t faBitmapStorage[9168];
static uint8_t faB64Value(uint8_t c) {
if(c>='A'&&c<='Z')return c-'A';
if(c>='a'&&c<='z')return c-'a'+26;
if(c>='0'&&c<='9')return c-'0'+52;
if(c=='+')return 62;
if(c=='/')return 63;
return 0;
}
static void initFaBitmaps() {
size_t pn=0;uint32_t acc=0;uint8_t bits=0;
for(size_t i=0;;i++){uint8_t c=pgm_read_byte(FA_BITMAP_PACKED+i);if(!c||c=='=')break;acc=(acc<<6)|faB64Value(c);bits+=6;if(bits>=8){bits-=8;if(pn>=sizeof(faPackedRaw))return;faPackedRaw[pn++]=(uint8_t)(acc>>bits);}}
if(pn!=sizeof(faPackedRaw))return;size_t ip=0,op=0;
while(op<9168&&ip<pn){uint8_t flags=faPackedRaw[ip++];for(uint8_t bit=0;bit<8&&op<9168;bit++){if(flags&(1U<<bit)){if(ip>=pn)return;faBitmapStorage[op++]=faPackedRaw[ip++];}else{if(ip+1>=pn)return;uint16_t code=((uint16_t)faPackedRaw[ip]<<8)|faPackedRaw[ip+1];ip+=2;size_t dist=(code>>4)+1,len=(code&15)+3;if(dist>op)return;while(len--&&op<9168){faBitmapStorage[op]=faBitmapStorage[op-dist];op++;}}}}
if(op!=sizeof(faBitmapStorage)||ip!=pn)return;
FA_C_STEP.data = faBitmapStorage + 0;
FA_C_TIMES.data = faBitmapStorage + 80;
FA_C_ULTRA.data = faBitmapStorage + 128;
FA_H_CANCEL.data = faBitmapStorage + 192;
FA_H_RESUME.data = faBitmapStorage + 240;
FA_L_CLOSED.data = faBitmapStorage + 304;
FA_L_INJ.data = faBitmapStorage + 368;
FA_L_PULSE.data = faBitmapStorage + 448;
FA_L_PUMP.data = faBitmapStorage + 512;
FA_L_REMAIN.data = faBitmapStorage + 560;
FA_L_RPM.data = faBitmapStorage + 624;
FA_M_ANYKEY.data = faBitmapStorage + 672;
FA_M_DONE.data = faBitmapStorage + 768;
FA_M_MEAS.data = faBitmapStorage + 832;
FA_M_PAUSE.data = faBitmapStorage + 1040;
FA_M_SETTINGS.data = faBitmapStorage + 1104;
FA_M_STOPPED.data = faBitmapStorage + 1200;
FA_R_BAD.data = faBitmapStorage + 1328;
FA_R_OK.data = faBitmapStorage + 1392;
FA_R_OPEN.data = faBitmapStorage + 1456;
FA_R_SHORT.data = faBitmapStorage + 1520;
FA_S_BACK.data = faBitmapStorage + 1664;
FA_S_CYL.data = faBitmapStorage + 1760;
FA_S_TIME.data = faBitmapStorage + 1904;
FA_T_CLEAN.data = faBitmapStorage + 1968;
FA_T_FULL.data = faBitmapStorage + 2064;
FA_T_LEAK.data = faBitmapStorage + 2176;
FA_T_MANUAL.data = faBitmapStorage + 2240;
FA_T_RES.data = faBitmapStorage + 2320;
FA_T_SINGLE.data = faBitmapStorage + 2416;
FA_V_ON.data = faBitmapStorage + 2464;
FA_W_CHECK.data = faBitmapStorage + 2544;
FA_W_START.data = faBitmapStorage + 2624;
FA_W_VENT.data = faBitmapStorage + 2688;
NB_PUMPCTL.data = faBitmapStorage + 2784;
NB_OFF.data = faBitmapStorage + 2912;
NB_FACTORY.data = faBitmapStorage + 3008;
NB_CLRQ.data = faBitmapStorage + 3200;
NB_HOLD.data = faBitmapStorage + 3456;
NB_CLRD.data = faBitmapStorage + 3616;
FA_T_COIL.data = faBitmapStorage + 3712;
NC_STAB.data = faBitmapStorage + 3968;
NC_W_DOWN.data = faBitmapStorage + 4048;
NC_W_DOWN2.data = faBitmapStorage + 4256;
NC_ALM_DEAD.data = faBitmapStorage + 4496;
NC_W_RANGE.data = faBitmapStorage + 4752;
NC_W_NOCAL.data = faBitmapStorage + 4976;
NC_QCHK.data = faBitmapStorage + 5120;
NC_P_TARGET.data = faBitmapStorage + 5232;
NC_P_GAUGE.data = faBitmapStorage + 5296;
NC_RECAL.data = faBitmapStorage + 5344;
NC_PASS.data = faBitmapStorage + 5600;
NC_FAIL.data = faBitmapStorage + 5664;
NC_P1.data = faBitmapStorage + 5696;
NC_P2.data = faBitmapStorage + 5808;
NC_DROP.data = faBitmapStorage + 5920;
NC_PAUSED.data = faBitmapStorage + 6048;
NC_CALMENU.data = faBitmapStorage + 6208;
NC_STEPN.data = faBitmapStorage + 6416;
UM_C_DUTY.data = faBitmapStorage + 6496;
UM_C_EXIT.data = faBitmapStorage + 6560;
UM_C_SAVED.data = faBitmapStorage + 6624;
UM_C_TITLE.data = faBitmapStorage + 6736;
UM_M_BACK.data = faBitmapStorage + 6880;
UM_M_MEAS.data = faBitmapStorage + 6976;
UM_M_OK.data = faBitmapStorage + 7104;
UM_M_WAIT.data = faBitmapStorage + 7152;
UM_TITLE.data = faBitmapStorage + 7232;
UM_N_ASK.data = faBitmapStorage + 7456;
UM_N_END.data = faBitmapStorage + 7600;
UM_N_FLOW1.data = faBitmapStorage + 7664;
UM_N_FLOW2.data = faBitmapStorage + 7728;
UM_N_FLOW3.data = faBitmapStorage + 7808;
UM_N_LEAK.data = faBitmapStorage + 7888;
UM_N_NORMAL.data = faBitmapStorage + 8016;
UM_N_R1.data = faBitmapStorage + 8224;
UM_N_R2.data = faBitmapStorage + 8336;
UM_N_R3.data = faBitmapStorage + 8448;
UM_N_RW_A.data = faBitmapStorage + 8560;
UM_N_RW_B.data = faBitmapStorage + 8768;
UM_N_VALVE.data = faBitmapStorage + 8976;
UM_N_WASH_A.data = faBitmapStorage + 9024;
UM_N_WASH_B.data = faBitmapStorage + 9104;
}
