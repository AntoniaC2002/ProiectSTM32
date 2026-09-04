#ifndef INC_APP_TYPES_H_
#define INC_APP_TYPES_H_

#include <stdint.h>

/* ---- Un frame CAN capturat de pe bus ---- */
typedef struct {
    uint32_t id;            /* identificatorul CAN (standard, 11 biti) */
    uint8_t  dlc;           /* numarul de octeti de date (0..8)        */
    uint8_t  data[8];       /* payload-ul propriu-zis                  */
    uint32_t timestamp_ms;  /* momentul receptiei, in tick-uri RTOS    */
    uint32_t rx_us;
} CanFrame_t;

/* ---- Tipurile de anomalii pe care le detecteaza IDS-ul ---- */
typedef enum {
    ALERT_NONE = 0,
    ALERT_UNKNOWN_ID,      /* ID care nu e in whitelist -> injectie    */
    ALERT_RATE_HIGH,       /* mesaje prea dese -> flood / DoS          */
    ALERT_RATE_LOW,        /* mesaje prea rare -> ECU cazut / suprimat */
    ALERT_PAYLOAD_INVALID  /* date in afara domeniului fizic asteptat  */
} AlertType_t;

/* ---- O alerta trimisa catre task-ul de raportare ---- */
typedef struct {
    AlertType_t type;
    uint32_t    id;            /* ID-ul CAN implicat                   */
    uint32_t    value;         /* context: rata masurata, valoare, etc */
    uint32_t    timestamp_ms;
} Alert_t;

/* Starea de securitate, partajata intre task-uri.
   Accesul se protejeaza cu mtxStats. */
typedef struct {
    uint32_t total_frames;
    uint32_t total_alerts;
    uint8_t  alarma_activa;     /* 1 = atac detectat, sistemul e in fail-safe */
    uint32_t ultima_alerta_ms;
    int32_t  temperatura_x10;   /* ultima temperatura masurata, in zecimi de grad */
    uint32_t lat_min_us;
    uint32_t lat_max_us;
    uint32_t lat_suma_us;
    uint32_t lat_count;
} SysStats_t;

extern SysStats_t g_stats;

#endif /* INC_APP_TYPES_H_ */
