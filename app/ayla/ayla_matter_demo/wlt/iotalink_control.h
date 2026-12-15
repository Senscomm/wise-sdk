#ifndef _IOTALINK_CONTROL_H
#define _IOTALINK_CONTROL_H




#include <lwip/sys.h>
#include "wise_wifi.h"
#include "wise_wifi_types.h"
#include "wise_system.h"

#include "scm_gpio.h"
#include "scm_timer.h"
#include "scm_adc.h"



typedef enum LIGHT_MODE{
 WHITE_MODE = 0,
 COLOR_MODE    ,  
// STATIC_MODE   ,  
 SCENE_MODE    , //预设
 MUSIC_MODE    , //本地音乐
 CUSTOME_MODE  ,//自定义4 
 MATTER_MODE  ,//暂时使用 避免同步问题 
 MODE_MAX   =6  
} LIGHT_MODE_E;

typedef enum RGB_SEQUENCE{
    RGB = 0,
 	RBG,
 	BRG,
 	BGR,
 	GRB,
 	GBR
} LIGHT_RGB_SEQUENCE_E;

typedef struct {
    u16 red;  
    u16 green;
    u16 blue;
}color_rgb_t;

typedef struct {
    u16 red;
    u16 green;
    u16 blue;
    u16 white;
    u16 warm;
}bright_data_t;

typedef struct __attribute__((packed)){

	u8 matter_state;

    u8 switch_status;             
    LIGHT_MODE_E mode;
    u8 bright;
	
    u8 temper;
	
	u32 color;

	u8 magicunit;//scene
	u8  speed;//music
	u16 custome_unit;
	
	u8  musicunit;//music
	u8  sensitivity;//灵敏度

	u8 rgb_sequence;
//  color_rgb_st color;
//  color_origin_t color_origin;
//  u32 countdown;

// 存放白彩时解析的数据
	bright_data_t target_val;

}light_ctrl_data_t;


//仅仅第一次初始化写入，后面从flash读取
int iotalink_light_ctrl_data_init(void);


LIGHT_MODE_E light_mode_get(void);

u8 light_bright_get( void);


void light_mode_set(LIGHT_MODE_E mode);
void light_power_set(bool on_off);
void light_speed_set(u16 speed);
void light_magicunit_set(u16 magicunit);
void light_sensitivity_set(u8 sensitivity);
void light_musicunit_set(u8 musicunit);
void light_bright_set(u8 bright);
void light_temper_set(u8 temper);
void light_color_set(u32 color);
void light_rgb_sequence_set(LIGHT_RGB_SEQUENCE_E rgb_sequence);

void light_custome_unit_update(uint16_t value);


void light_mode_update(LIGHT_MODE_E locol_mode);
void light_power_update(bool on_off);
void light_brightness_update(uint32_t value);
void light_scene_update(uint16_t value);
void light_speed_update(uint32_t value);
void light_temperature_update(uint32_t value);
void light_color_update(uint32_t value);
void light_music_update(uint32_t value);
void light_sensitivity_update(uint32_t value);
void light_rgb_sequence_update(uint32_t value);







void iotalink_light_ctrl_process(void);

void iotalink_control_timer_init( void );

//定时器回调
void countdown_timer_cb(void *arv);
void auto_timer_cb(void *arv);
void flash_timer_cb(void *arv);

void auto_flash_operation_init(void);


void wlt_ble_remote_control(u8 keyvalue);

void set_auto_flag(u8 state);
void iotalink_button_state_set(u8 state);

/*
 * 定时开/关灯模块
 *
 * BLE 协议:
 *   1) 时间同步帧  0x1D 0x0B:
 *      byte0 帧头 0x1D
 *      byte1 指令 0x0B
 *      byte2 子命令: 0x01=APP下发时间  0x02=APP查询设备时间
 *      byte3 小时 0-23
 *      byte4 分钟 0-59
 *      byte5 秒   0-59
 *      byte6 周    1-7 (1=周日, 2-7=周一~周六)
 *      byte7 预留 0xFF
 *      byte8 结束帧 0xD1
 *
 *   2) 定时开/关灯帧 0x1D 0x0A:
 *      byte0 帧头 0x1D
 *      byte1 指令 0x0A
 *      byte2 子命令: 0x01=APP下发定时  0x02=APP查询定时  0x03=设备上报定时
 *      byte3 开关: 0x0F=定时开灯  0x00=定时关灯
 *      byte4 小时 0-23
 *      byte5 分钟 0-59
 *      byte6 周循环掩码: bit0~bit6 = 周一~周日;
 *             0x00 表示不循环, 到点后只执行 1 次(单次定时)
 *      byte7 预留 0xFF
 *      byte8 结束帧 0xD1
 */

 /* 协议常量 */
#define BLE_FRAME_HEAD			0x1D
#define BLE_FRAME_TAIL			0xD1
#define BLE_FRAME_LEN			9

#define BLE_CMD_SCHEDULE		0x0A	/* 定时开/关灯 */
#define BLE_CMD_TIME			0x0B	/* 时间同步 */

#define BLE_SUB_SET				0x01	/* APP -> 设备: 下发 */
#define BLE_SUB_QUERY			0x02	/* APP -> 设备: 查询 */
#define BLE_SUB_REPORT			0x03	/* 设备 -> APP: 上报 */

#define BLE_ONOFF_ON			0x0F	/* 定时开灯 */
#define BLE_ONOFF_OFF			0x00	/* 定时关灯 */

/* 定时条目上限(开/关组合) */
#define SCHEDULE_MAX			2

/* 定时数据在 FLASH_PARTITION_TMP 内的存放位置:
 * 灯光数据在 offset 0, 定时数据紧跟其后 (offset = sizeof(sg_light_ctrl_data)).
 * flash 任务保存时整块擦除后两份数据一起重写, 互相保护.
 * 注意: 定时数据不做独立 magic 校验, 依赖条目自身字段合法性判断有效性. */

typedef struct __attribute__((packed)) {
	u8 enable;
	u8 onoff;		/* 0x0F=定时开灯 0x00=定时关灯, 0xFF=空条目(无效) */
	u8 hour;		/* 0-23 */
	u8 min;			/* 0-59 */
	u8 week_mask;	/* bit0-bit6 = 周一~周日; 0x00=单次执行(不循环, 执行后自动删除) */
} schedule_entry_t;

/* 设备时间来源(优先级: WIFI(SNTP) > BLE > 无) */
enum wlt_time_src {
	TIME_SRC_NONE = 0,
	TIME_SRC_BLE,
	TIME_SRC_WIFI,
};

/* 设备本地时间(周为协议编码: 1=周日, 2-7=周一~周六) */
typedef struct {
	u8 hour;
	u8 minute;
	u8 sec;
	u8 week;
} sysdate_t;

/*
 * SNTP 时间时区偏移(分钟), 用于 WiFi 校准时把 sntp.c 获取的 UTC 时间
 * 换算成设备本地时间写进 sysdate(BLE 下发时间/定时匹配均按 sysdate):
 *   - 0        : 纯 UTC 时间(默认, 严格使用 SNTP 的 UTC 值)
 *   - 8 * 60   : 东八区(国内产品建议)
 *   - (-5 * 60): 美东等 UTC-5 时区
 * 无 Ayla 云下发时区后, 设备本地时区固定由此宏决定.
 */
#define WLT_TZ_DEFAULT_OFFSET_MIN		0	/* 0=UTC; 国内产品改 8*60 */
#define WLT_TZ_MAX_OFFSET_MIN		    840		/* 合法范围: -840 ~ +840 (UTC-14 ~ UTC+14) */

/* 定时条目表(app_main 中开机从 flash 读取, flash 任务保存) */
extern schedule_entry_t sg_schedule[SCHEDULE_MAX];

/* 当前时区偏移(分钟, UTC 基准):
 * APP 通过 0x1D/0x0C 帧下发后更新, 开机从 flash 读取(紧跟定时数据之后),
 * 从未设置过时保持 WLT_TZ_DEFAULT_OFFSET_MIN(纯 UTC).
 * wlt_time_sync_from_wifi() 用它把 UTC 换算成本地时间. */
extern s16 wlt_tz_offset_min;

/* update report via ble to app*/
extern int adb_hyd_svc_send(u8 *buf, u16 length);


void onoff_timer_cb(void *arg);

#endif
