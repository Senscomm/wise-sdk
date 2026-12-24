


#include "iotalink.h"
#include "scm_flash.h"
#include "queue.h"


bool MUSIC_LOCAL_MODE;	
bool LOCAL_MAGIC_MODE =1;	
// 倒计时定时器
osTimerAttr_t countdown_timer_attr;
static osTimerId_t countdown_timer;
// 自动模式定时器
osTimerAttr_t auto_timer_attr;
static osTimerId_t auto_timer;

osTimerAttr_t flash_timer_attr;
static osTimerId_t flash_timer;

osTimerId_t onoff_timer;			/* 定时开关灯定时器 */
static osTimerAttr_t onoff_timer_attr;

/* 定时条目表(app_main 中开机从 flash 读取, flash 任务保存) */
schedule_entry_t sg_schedule[SCHEDULE_MAX];
static u8 sg_schedule_fired[SCHEDULE_MAX];

sysdate_t sysdate;
static u8 time_src = TIME_SRC_NONE;	/* 时间来源 */
static u8 time_valid = 0;			/* 时间是否有效 */
static u8 wifi_time_synced = 0;		/* WiFi SNTP 是否已同步过 */
s16 wlt_tz_offset_min = WLT_TZ_DEFAULT_OFFSET_MIN;

static u8  auto_flag =0;

// AUTO模式循环的灯效编号
static const u8 auto_mode_list[6] = {1, 2, 41, 42, 57, 58};
static u8 auto_mode_index = 0;  // 当前灯效索引


// 	云端或面板控制参数
light_ctrl_data_t sg_light_ctrl_data;

/* WCT(0x1D 0x05 0x04) APP直传白/黄灯色值:
 * wct_cold -> 白灯色值(0-100), 送 RGB 三通道同值混白光(rgbsingleColor), 不乘亮度;
 * wct_warm -> 黄灯色值(0-100), 送暖光 PWM, 由 wlt_light_set_rgbcw 内 ×当前亮度;
 * wct_direct=1 时 WHITE_MODE 输出用直传值替代 temper 公式推导.
 * 该状态持续有效, 直到色温/亮度/彩光等其它控制显式覆盖(见 light_temper_set). */
static u8  wct_direct = 0;
static u16 wct_cold   = 0;
static u16 wct_warm   = 0;

//仅仅第一次初始化写入，后面从flash读取
int iotalink_light_ctrl_data_init(void)
{

	printf("==============iotalink_light_ctrl_data_init===========\n");
	
	sg_light_ctrl_data.switch_status = 1;

#if 1
	//sg_light_ctrl_data.mode = SCENE_MODE;

	sg_light_ctrl_data.mode =WHITE_MODE;

	sg_light_ctrl_data.magicunit = 1;
	sg_light_ctrl_data.custome_unit= 1;//
	
	sg_light_ctrl_data.musicunit = 1;

	sg_light_ctrl_data.bright = 100;
	sg_light_ctrl_data.temper = 50;
	sg_light_ctrl_data.sensitivity = 50;
	sg_light_ctrl_data.speed = 50;
	sg_light_ctrl_data.color=0x00ff0000;
#else
	sg_light_ctrl_data.mode = MUSIC_MODE;
	sg_light_ctrl_data.musicunit = 0;
#endif
	sg_light_ctrl_data.target_val.red  =100;
	sg_light_ctrl_data.target_val.green = 100;
	sg_light_ctrl_data.target_val.blue =100;

	iotalink_light_ctrl_process();

}


void iotalink_control_timer_init( void )
{
	//定时器初始化
	countdown_timer = osTimerNew(countdown_timer_cb, osTimerOnce, NULL, &countdown_timer_attr);
	auto_timer = osTimerNew(auto_timer_cb, osTimerPeriodic, NULL, &auto_timer_attr);
	flash_timer = osTimerNew(flash_timer_cb, osTimerOnce, NULL, &flash_timer_attr);

	// 定时开关灯定时器(1s 周期): sysdate 计时 + 定时开/关灯匹配
	// 注: 定时数据由 app_main 开机时从 flash 读取, 此处不再调用 load
	onoff_timer = osTimerNew(onoff_timer_cb, osTimerPeriodic, NULL, &onoff_timer_attr);
	osTimerStart(onoff_timer, MS_TO_TICKS(1000));

	//消息线程初始化
	auto_flash_operation_init();

}


LIGHT_MODE_E light_mode_get()
{

	return  sg_light_ctrl_data.mode;

}

u8 light_bright_get( void )
{
	return sg_light_ctrl_data.bright;
}


void light_mode_set(LIGHT_MODE_E mode)
{

	if(mode>=MODE_MAX)return;
	sg_light_ctrl_data.mode = mode;

	my_printf("light_mode_set==%d \n",mode);
	light_mode_update(mode);

}

void light_power_set(bool on_off)
{
	
	sg_light_ctrl_data.switch_status = on_off;
	
    light_power_update(on_off);
	
}
void light_bright_set(u8 bright)
{

	if(bright<=0 || bright>100) bright =1;//限制最低亮度
	
	sg_light_ctrl_data.bright = bright;

	my_printf("light_bright_set %d\r\n", bright);	

	light_brightness_update(bright);
	
}

void light_temper_set(u8 temper)
{
	wct_direct = 0;	/* 色温控制优先: 退出 WCT 直传, 恢复 temper 公式推导 */
	sg_light_ctrl_data.temper = temper;
	
	my_printf("light_temper_set==%d \n",temper);
	
	light_temperature_update(temper);	

}

void cwrgb_target_val_set (unsigned short cold, unsigned short warm,unsigned short red, unsigned short green,unsigned short blue)
{
	sg_light_ctrl_data.target_val.white = cold;	
	sg_light_ctrl_data.target_val.warm  = warm;
	sg_light_ctrl_data.target_val.red   = red;
	sg_light_ctrl_data.target_val.green = green;
	sg_light_ctrl_data.target_val.blue  = blue;
}

void light_color_set(u32 color)
{
	sg_light_ctrl_data.color = color;
	light_color_update(color);
}

void light_magicunit_set(u16 magicunit)
{

	//if(SCENE_MODE != sg_light_ctrl_data.mode)		
	if(0 ==sg_light_ctrl_data.switch_status)
	return;
	
	sg_light_ctrl_data.magicunit = magicunit;
	
	light_scene_update(magicunit);

	my_printf("light_magicunit_set==%d \n",magicunit);	

}

void light_custome_unit_set(u16 custome_unit)
{

	//if(SCENE_MODE != sg_light_ctrl_data.mode)		
	if(0 ==sg_light_ctrl_data.switch_status)
	return;
	
	sg_light_ctrl_data.custome_unit = custome_unit;
	
	light_custome_unit_update(custome_unit);
	my_printf("light_custome_unit_set==%d \n",custome_unit);	

}


// 0-100 幻彩速度处理	
void light_speed_set(u16 speed)
{
	extern unsigned char magic_rate;
	
	if(speed>100)return;
	
// 分阶梯处理

	sg_light_ctrl_data.speed = speed;

	if(speed<20) magic_rate=(250-speed);
	else if (speed<80)magic_rate=(105-speed);
	else magic_rate=(103-speed);

	my_printf("light_speed_set==%d magic_rate %d \n",speed,magic_rate);	


	light_speed_update(speed);

}

void light_musicunit_set(u8 musicunit)
{
	if(0 ==sg_light_ctrl_data.switch_status)
	return;
	
	sg_light_ctrl_data.musicunit = musicunit;

	light_music_update(musicunit);
}



void light_sensitivity_set(u8 sensitivity)
{
	

	sg_light_ctrl_data.sensitivity = sensitivity;

	extern u8 MUSIC_SENSITIVITY ; // 用于律动灵敏度调整

	// MUSIC_SENSITIVITY = 500 - (100-sensitivity)*4; // 用于律动灵敏度调整0-100--> 500 -100
	MUSIC_SENSITIVITY = 500 - (sensitivity)*4; // 用于律动灵敏度调整0-100--> 100 -500

	printf("light_sensitivity_set==%d  MUSIC_SENSITIVITY %d \n",sensitivity,MUSIC_SENSITIVITY);

	light_sensitivity_update(sensitivity);

}

void light_rgb_sequence_set(LIGHT_RGB_SEQUENCE_E rgb_sequence)
{
	

	sg_light_ctrl_data.rgb_sequence = rgb_sequence;

	light_rgb_sequence_update(rgb_sequence);
	
}


//----------------------------------- 解析&&处理 ---------------------------------------------------------------/



void light_ctrl_data_calculate_cw(u16 temperatue,  bright_data_t *result)
{
	/* 统一为"暖光百分比"语义(与平安灯 warm_pct 一致):
	 * temperatue 越大越暖 -> warm 越大, white(冷光/RGB混白) 越小.
	 * 例: temper=0 -> 全冷光(c=100,w=0); temper=100 -> 全暖光(c=0,w=100). */
	result->warm  = (temperatue > 100) ? 100 : temperatue;
	result->white = 100 - result->warm;
}
void light_ctrl_data_calculate_rgb(u32 color,  bright_data_t *result)
{

	result->red   =  (color>>16) & 0xFF;
	result->green  = (color>>8) & 0xFF;
	result->blue = color & 0xFF;

}


void iotalink_light_ctrl_process(void)
{

	if(auto_flag==0)	osTimerStop(auto_timer) ;

	// rgb_colorful_buffer_clean();
	// rgb_value_sync();
	
	if( sg_light_ctrl_data.mode == COLOR_MODE ||
		sg_light_ctrl_data.mode == SCENE_MODE ||
		sg_light_ctrl_data.mode == CUSTOME_MODE ||
		sg_light_ctrl_data.mode == MUSIC_MODE )
	{
		wlt_led_pwm_set_duty(0,0);
	}
	
	LOCAL_MAGIC_MODE =0;
	MUSIC_LOCAL_MODE =0;

//5s自动保存
	osTimerStart(flash_timer, MS_TO_TICKS(5000)) ;

	/*******************>>> 开灯 <<<****************************/
	if (sg_light_ctrl_data.switch_status) 
	{
		switch (sg_light_ctrl_data.mode)
		{
			case WHITE_MODE :

				if (wct_direct) {
					/* WCT 直传: buf[3]=白灯色值->cold(RGB混白), buf[4]=黄灯色值->warm(PWM×亮度) */
					sg_light_ctrl_data.target_val.white = wct_cold;
					sg_light_ctrl_data.target_val.warm  = wct_warm;
				} else {
					/* 非 WCT 直传: 按统一的暖光百分比语义计算冷/暖光.
					 * 注意: 不要再强制 white=0, 否则冷光/RGB混白永远不亮. */
					light_ctrl_data_calculate_cw(sg_light_ctrl_data.temper,&sg_light_ctrl_data.target_val);
				}
				printf(" c %d  w %d \n",sg_light_ctrl_data.target_val.white,sg_light_ctrl_data.target_val.warm);
				wlt_light_set_rgbcw(sg_light_ctrl_data.target_val.white,sg_light_ctrl_data.target_val.warm,0,0,0);

				
				break;
			case COLOR_MODE :


			    light_ctrl_data_calculate_rgb(sg_light_ctrl_data.color, &sg_light_ctrl_data.target_val);
				printf("-------------> rgb %d  %d %d \n",sg_light_ctrl_data.target_val.red,sg_light_ctrl_data.target_val.green,sg_light_ctrl_data.target_val.blue);
				wlt_light_set_rgbcw(0,0,sg_light_ctrl_data.target_val.red,sg_light_ctrl_data.target_val.green,sg_light_ctrl_data.target_val.blue);

			
				break;
			case SCENE_MODE :
			case CUSTOME_MODE:
				LOCAL_MAGIC_MODE =1;
				iotalink_magic_process_init();			
				break;
			case MUSIC_MODE :
				MUSIC_LOCAL_MODE = 1;
				break;
			case MATTER_MODE://临时显示
				wlt_light_set_rgbcw(sg_light_ctrl_data.target_val.white,sg_light_ctrl_data.target_val.warm,sg_light_ctrl_data.target_val.red,sg_light_ctrl_data.target_val.green,sg_light_ctrl_data.target_val.blue);
			default:
				
				break;
		}

	} 
	else	//onoff ctrl state -- turn off
	{

		sg_light_ctrl_data.switch_status = 0;
		MUSIC_LOCAL_MODE = 0;
		LOCAL_MAGIC_MODE = 0;
	}

}


/* BLE 下发时间(已做范围校验, 周为协议编码 1=周日, 2-7=周一~周六) */
void wlt_time_set(u8 hour, u8 min, u8 sec, u8 week);

/* 向 APP 上报当前时间(0x1D 0x0B 0x01 格式 notify) */
void wlt_time_report(void);

/* APP 下发一条定时(同"开关+时+分"覆盖更新; week_mask=0 表示单次执行,
 * 到点执行 1 次后自动删除并保存 flash) */
void wlt_schedule_set(u8 onoff, u8 hour, u8 min, u8 week_mask);

/* 向 APP 逐条上报全部有效定时(0x1D 0x0A 0x03 格式 notify) */
void wlt_schedule_report_all(void);

/* 查询当前时间是否有效(BLE 设置过或 WiFi 同步过) */
u8 wlt_time_is_valid(void);

/* 查询当前有效定时条目数 */
u8 iotalink_schedule_count(void);

/* ---------------- SNTP 时间同步(ntp.aliyun.com/time.aws.com) ---------------- */

/* SNTP 同步成功回调(LwIP 线程中执行, 由 sntp.c 的 sntp_set_system_time 调用):
 * 1. 把 sntp.c 获取的 UTC 时间写入系统时间(gettimeofday 可读);
 * 2. 立即校准本地走时 sysdate(供定时开/关灯匹配), 并重新武装触发标志. */

#include <sys/time.h>			/* settimeofday/gettimeofday */
#include <sntp/sntp.h>			/* lwIP SNTP: sntp_init/setservername/... */

/* WiFi 连接/SNTP 同步后, 用 sntp.c 获取的 UTC 时间(+WLT_TZ_OFFSET_MIN)校准 sysdate. */
void wlt_time_sync_from_wifi(void);

static void wlt_sntp_sync_cb(uint32_t sec, uint32_t us)
{
	struct timeval tv;

	tv.tv_sec = sec;
	tv.tv_usec = us;
	settimeofday(&tv, NULL);

	wlt_time_sync_from_wifi();
}

/* 配置 NTP 服务器(time.aws.com)并启动 SNTP, 需 WiFi 已连接(有 DNS) */
void iotalink_sntp_start(void)
{
	// sntp_setservername(0, "ntp.aliyun.com");
	// sntp_set_time_sync_notification_cb(wlt_sntp_sync_cb);
	// sntp_init();
	// my_printf("sntp start: ntp.aliyun.com\r\n");

	sntp_setservername(0, "time.aws.com");
	sntp_set_time_sync_notification_cb(wlt_sntp_sync_cb);
	sntp_init();
	my_printf("sntp start: time.aws.com\r\n");
}

/* 查询 WiFi 是否已连接(拿到 IP 即认为已连) */
u8 iotalink_wifi_is_connected(void)
{
	wifi_ip_info_t info;

	if (wise_wifi_get_ip_info(WIFI_IF_STA, &info) == WISE_OK) {
		printf("WiFi IP: %d.%d.%d.%d\n", info.ip.addr & 0xFF, (info.ip.addr >> 8) & 0xFF, (info.ip.addr >> 16) & 0xFF, (info.ip.addr >> 24) & 0xFF);
		return (info.ip.addr != 0);
	}
	return 0;
}



void wlt_ble_app_control(u8 *buf, u16 length)
{
	printf("wlt_ble_app_control recv : \n");
	set_auto_flag(0);

	for (int i = 0; i < length; i++) 
	{
		printf("%02x ", buf[i]);
	}
	printf("\n");

	if(buf[0]!= 0x1D) //头
	return;
	u8 cmd = buf[1];
	switch(cmd)
	{
		case 0x24:  // get time difference ot UTC
			//帧校验: 长度9 + 结束帧0xD1 (帧头0x1D上方已判断)
			if(buf[8] != BLE_FRAME_TAIL)
			break;

			int8_t time_diff_hour;

			if(buf[2] == BLE_SUB_SET)//0x01: APP下发时间
			{
				time_diff_hour = buf[4];
				wlt_tz_offset_min = time_diff_hour * 60;
				if(buf[3] == 0x00) //get time difference ot UTC
				{
					wlt_tz_offset_min = -wlt_tz_offset_min;
					printf("wlt_ble_app_control: tz_offset_min=%d\n", wlt_tz_offset_min);
				}else if(buf[3] == 0x01){ 
					printf("wlt_ble_app_control: tz_offset_min=%d\n", wlt_tz_offset_min);
				}

				if (flash_timer != NULL) // save time diffrence, 
				{
					osTimerStart(flash_timer, MS_TO_TICKS(5000));	// 5 seconds save data to flash
				}
			}
			
			return;

		case 0x0B://BLE 时间同步/查询 (0x1D 0x0B)
			//帧校验: 长度9 + 结束帧0xD1 (帧头0x1D上方已判断)
			if(buf[8] != BLE_FRAME_TAIL)
			break;

			if(buf[2] == BLE_SUB_SET)//0x01: APP下发时间
			{
				//byte3 时, byte4 分, byte5 秒, byte6 周(1=周日, 2-7=周一~周六)
				wlt_time_set(buf[3], buf[4], buf[5], buf[6]);
			}
			else if(buf[2] == BLE_SUB_QUERY)//0x02: APP查询设备时间
			{
				wlt_time_report();
			}
			return;	//时间帧不涉及灯控,直接返回避免刷新灯光

		case 0x0A://BLE 定时开/关灯 (0x1D 0x0A)
			//帧校验: 长度9 + 结束帧0xD1 (帧头0x1D上方已判断)
			if(buf[8] != BLE_FRAME_TAIL)
			break;

			if(buf[2] == BLE_SUB_SET)//0x01: APP下发定时数据
			{
				//byte3 开关(0x0F开/0x00关), byte4 时, byte5 分, byte6 周掩码(bit0~bit6=周一~周日)
				wlt_schedule_set(buf[3], buf[4], buf[5], buf[6]);
			}
			else if(buf[2] == BLE_SUB_QUERY)//0x02: APP查询设备定时数据, 设备逐条以0x03上报
			{
				wlt_schedule_report_all();
			}

			return;	//定时帧不涉及灯控,直接返回避免刷新灯光


		case 1://亮度
		
			light_bright_set(buf[3]);

			break;
		case 2://速度
		
			light_speed_set(buf[2]);

			break;		
		case 3://
			//经典/场景 buf[2]1/2
			//模式号 buf[3]212/33
			if(buf[2] ==1) //
			{
				light_mode_set(CUSTOME_MODE);		
				light_custome_unit_set( buf[3] );

			}
			else if(buf[2] ==2)
			{
				light_mode_set(SCENE_MODE);
				light_magicunit_set( buf[3] );
	
			}
	
			break;	
		case 4://开关 buf[3]

			if(buf[3])
			light_power_set(1);
			else
			light_power_set(0);	
			
			break;
		case 5://  Byte2: 控制灯珠类。
			/* 0 保留；
			1 表示设置 RGB 彩灯颜色值； 
			2 表示设置 W 白灯色值；
			3 表示设置 CT 黄灯色值；
			4 表示设置 WCT 白灯和黄灯色值；
			Byte3: 
			Byte2 == 1 时表示红色值   0-255；
			Byte2 == 2 时表示白灯色值 0-100；
			Byte2 == 3 时表示黄灯色值 0-100；
			Byte2 == 4 时表示白灯色值 0-100；
			Byte4: 
			Byte2 == 4 时表示黄灯色值 0-100*/

			if(buf[2] ==1) //RGB
			{

				light_mode_set(COLOR_MODE);
				u32 rgb_color = buf[3]<<16|buf[4]<<8|buf[5];

				light_color_set(rgb_color);
				


			}
			else if(buf[2] ==2) //W 白灯: buf[3]=白灯值(0-100, 越大越白). 冷光=buf[3], 暖光=100-buf[3]
			{
				wct_direct = 0;  /* 退出 WCT 直传, 走统一的暖光百分比公式 */
				light_mode_set(WHITE_MODE);
				light_temper_set(100 - ((buf[3] > 100) ? 100 : buf[3]));
			}
			else if(buf[2] ==3) //CT 黄灯: buf[3]=黄灯/暖光百分比(0-100, 越大越暖)
			{
				wct_direct = 0;
				light_mode_set(WHITE_MODE);
				light_temper_set((buf[3] > 100) ? 100 : buf[3]);
			}
			else if(buf[2] ==4) //WCT: buf[3]=白灯值(RGB混白冷光), buf[4]=黄灯值(暖光PWM), 两者独立
			{
				/* 例: 1D 05 04 18 4C FF FF FF D1 -> 白24(混白), 黄76(暖光), 暖光实际占空比=76*bright/100 */
				wct_cold = (buf[3] > 100) ? 100 : buf[3];
				wct_warm = (buf[4] > 100) ? 100 : buf[4];
				/* 同步 Matter 温度属性为暖光值; 直接赋值不走 light_temper_set, 避免它清掉 wct_direct.
				 * 即便后续 Matter 属性回写触发 light_temper_set(wct_warm) 清掉标志, else 分支
				 * 用新公式 warm=temper 也能得到正确结果, 不会反转. */
				sg_light_ctrl_data.temper = wct_warm;
				wct_direct = 1;
				light_mode_set(WHITE_MODE);
			}	 
			break;	
		case  6://律动效果
			light_mode_set(MUSIC_MODE);
			light_musicunit_set(buf[2]);//1-6

			break;
		case  7://灵敏度
			light_sensitivity_set(buf[2]);
			break;
		default :
		
			break;


	}
	
	
	iotalink_light_ctrl_process();
	
}

// 键值宏定义

#define HYD_KEY_R1_L    	0
#define HYD_KEY_R1_M    	7
#define HYD_KEY_R1_R    	10
#define HYD_KEY_R2_L    	3
#define HYD_KEY_R2_M    	6
#define HYD_KEY_R2_R    	13
#define HYD_KEY_R3_L    	2
#define HYD_KEY_R3_M    	9
#define HYD_KEY_R3_R    	12
#define HYD_KEY_R4_L    	5
#define HYD_KEY_R4_R    	15
#define HYD_KEY_R5_M    	8
#define HYD_KEY_R6_L    	4
#define HYD_KEY_R6_R    	14

#define OFF_1H 	(60*60*1000)
#define OFF_2H  (120*60*1000)
#define OFF_3H  (240*60*1000)
#define OFF_4H   (320*60*1000)


// 初始化颜色数据
u32 color_list[] = {
   0xFF0000 ,//红
   0xFFA500,//  {"橙 (Orange)", 
   0xFFFF00,// {"黄 (Yellow)",  
   0x00FF00, //  {"绿 (Green)",  
   0x00FFFF,  // {"青 (Cyan)",
   0x0000FF,/// {"蓝 (Blue)",  
   0x800080, // {"紫 (Violet)"
   0xFFFFFF} ; // {"白 (White)",
// u8 write_list[]={100,0};
u8 write_list[]={100,0};


void countdown_timer_cb(void *arv)
{

	my_printf("countdown_timer_cb");
	osTimerStop(countdown_timer);

	light_power_set(0);
	iotalink_light_ctrl_process();	
}
// 引入 FreeRTOS 核心头文件
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "event_groups.h"

// 操作参数结构体
typedef struct {
    uint8_t op_type;        // 操作类型：1=auto操作，2=flash操作
} op_param_t;

// 原生事件标志组
#define FLASH_OP_EVENT    (1UL << 0)  // Flash操作事件标志
EventGroupHandle_t xFlashEventGroup;  // FreeRTOS 事件标志组句柄

//
#define FLASH_THREAD_STACK_SIZE  1024
QueueHandle_t xFlashMsgQueue;         // FreeRTOS 消息队列句柄


void iotalink_auto_flash_operation_task(void *arg)
{
    op_param_t op_param;
    BaseType_t xQueueStatus;          // FreeRTOS 队列操作返回值
    EventBits_t uxEventFlags;         // FreeRTOS 事件标志返回值

    while (1)
    {
        // 参数说明：
        // 1. 事件标志组句柄 2. 等待的标志 3. 等待后自动清除标志 4. 仅匹配一个标志 5. 永久阻塞
        uxEventFlags = xEventGroupWaitBits( xFlashEventGroup,FLASH_OP_EVENT, pdTRUE,  pdFALSE, portMAX_DELAY );

        if ((uxEventFlags & FLASH_OP_EVENT) != 0)
        {
            // 从消息队列取出操作参数（非阻塞）
            xQueueStatus = xQueueReceive( xFlashMsgQueue, &op_param,0);

            if (xQueueStatus == pdPASS)  // FreeRTOS 队列成功返回 pdPASS
            {
                switch (op_param.op_type)
                {
                    case 1: // auto 操作

					    my_printf("AUTO  \n");
						#if 1
                        if( sg_light_ctrl_data.switch_status == 0 ) break;
                        light_mode_set(CUSTOME_MODE);
                        // 使用数组索引循环切换10种灯效
                        auto_mode_index++;
                        if(auto_mode_index >= 6) auto_mode_index = 0;
                        sg_light_ctrl_data.custome_unit = auto_mode_list[auto_mode_index];
                        my_printf("---sg_light_ctrl_data.custome_unit==%d (index=%d)\n", sg_light_ctrl_data.custome_unit, auto_mode_index);
                        light_custome_unit_set(sg_light_ctrl_data.custome_unit);
                        iotalink_light_ctrl_process();
                      
						#endif
						break;
                    case 2: // flash 操作
                    
                    	taskENTER_CRITICAL();
                        scm_partition_erase(FLASH_PARTITION_TMP, 0, 4096);
                        scm_partition_write(FLASH_PARTITION_TMP, 0, &sg_light_ctrl_data, sizeof(sg_light_ctrl_data));
						scm_partition_write(FLASH_PARTITION_TMP, sizeof(sg_light_ctrl_data), &sg_schedule, sizeof(sg_schedule));
						//时区数据(2字节)紧跟定时数据之后
                        scm_partition_write(FLASH_PARTITION_TMP, sizeof(sg_light_ctrl_data) + sizeof(sg_schedule), &wlt_tz_offset_min, sizeof(wlt_tz_offset_min));
					    taskEXIT_CRITICAL();

						my_printf("scm_partition_write OK \n");
						 
                        break;

                    default:
                        break;
                }
            }
            memset(&op_param, 0, sizeof(op_param));
        }
    }
}

// 5. 初始化函数改为 FreeRTOS 原生 API
void auto_flash_operation_init(void)
{
    // 创建 FreeRTOS 事件标志组
    xFlashEventGroup = xEventGroupCreate();
    if (xFlashEventGroup == NULL)
    {
        // 初始化失败处理
        while(1);
    }

    // 创建  消息队列（参数：队列深度、每个元素大小、队列属性）
    xFlashMsgQueue = xQueueCreate(4, sizeof(op_param_t));
    if (xFlashMsgQueue == NULL)
    {
        while(1);
    }

	osThreadAttr_t attr = {
	.name 		= "iotalnk__auto_flash_thread",
	.stack_size = FLASH_THREAD_STACK_SIZE,
	.priority 	= osPriorityNormal,    //osPriorityNormal  = 24
	};
	osThreadNew(iotalink_auto_flash_operation_task, NULL, &attr);
}

// 6. auto_timer_cb 定时器回调
void auto_timer_cb(void *arg)
{
	my_printf("auto_timer_cb \n");
	
#if 1 
    op_param_t op_param = {
        .op_type = 1,  // auto_timer_cb 操作
    };
    // 软件定时器→服务线程上下文→用xQueueSend（非FromISR）
    BaseType_t xQueueStatus = xQueueSend(  xFlashMsgQueue, &op_param,0  );// 非阻塞发送

    if (xQueueStatus != pdPASS)
    {
        my_printf("auto_timer_cb: queue full! \n"); // 调试：队列满会导致数据丢失
        osTimerStop(auto_timer); // 停止定时器，避免无限循环
        auto_flag = 0; // 重置AUTO标志
        return;
    }

    // 发送事件标志（普通版本）
    xEventGroupSetBits(xFlashEventGroup, FLASH_OP_EVENT);

#else
	if( sg_light_ctrl_data.switch_status == 0 ) break;
	light_mode_set(CUSTOME_MODE);
	sg_light_ctrl_data.custome_unit++;
	if(sg_light_ctrl_data.custome_unit > 20) sg_light_ctrl_data.custome_unit = 1;
	my_printf("---sg_light_ctrl_data.custome_unit==%d \n", sg_light_ctrl_data.custome_unit);
	light_custome_unit_set(sg_light_ctrl_data.custome_unit);
	iotalink_light_ctrl_process();

#endif
}

// flash_timer_cb 定时器回调
void flash_timer_cb(void *arg)
{
    my_printf("flash_timer_cb \n");

    op_param_t op_param = {
        .op_type = 2,  // flash 操作
    };
    BaseType_t xQueueStatus = xQueueSend(  xFlashMsgQueue, &op_param,0  );// 非阻塞发送
    if (xQueueStatus != pdPASS)
    {
        my_printf("flash_timer_cb: queue full! \n"); // 调试：队列满会导致数据丢失
        return;
    }

    // 发送事件标志（普通版本）
    xEventGroupSetBits(xFlashEventGroup, FLASH_OP_EVENT);

}


void set_auto_flag(u8 state)
{
	auto_flag = state;
}


void wlt_ble_remote_control(u8 keyvalue)
{

	static u8  color_i =0;
	static u8  write_i =0;

	switch(keyvalue)
	{
		case HYD_KEY_R1_L://开关	
			light_power_set(!sg_light_ctrl_data.switch_status);
			//iotalink_light_ctrl_process();

			if(auto_flag)wlt_ble_remote_control(HYD_KEY_R1_M);
			break;
				case HYD_KEY_R1_M://AUTO
	
			auto_flag =1;
			auto_mode_index = 0;  // 从第一个灯效开始
			sg_light_ctrl_data.custome_unit = auto_mode_list[auto_mode_index];
			auto_timer_cb(NULL);
			osTimerStart(auto_timer, MS_TO_TICKS(20000)) ;
			
			break;
		case HYD_KEY_R2_L://1H  倒计时关？？？
			if(	sg_light_ctrl_data.switch_status ==0) return;
		//	osTimerStart(countdown_timer,   MS_TO_TICKS(6*1000)) ;
			osTimerStart(countdown_timer,   MS_TO_TICKS(OFF_1H)) ;
			//倒计时提醒
			light_power_set(0);
			iotalink_light_ctrl_process();
			wlt_light_set_rgbcw(0,0,0,0,0);
			wlt_ms_delay(100);
			light_power_set(1);
			//iotalink_light_ctrl_process();	
			break;
		case HYD_KEY_R2_M://2H
			if(	sg_light_ctrl_data.switch_status ==0) return;
		//	osTimerStart(countdown_timer,   MS_TO_TICKS(12*1000)) ;
			osTimerStart(countdown_timer,   MS_TO_TICKS(OFF_2H)) ;
						//倒计时提醒
			light_power_set(0);
			iotalink_light_ctrl_process();
			wlt_light_set_rgbcw(0,0,0,0,0);
			wlt_ms_delay(100);
			light_power_set(1);
			//iotalink_light_ctrl_process();	
			break;
		case HYD_KEY_R3_L://3H
		
			if(	sg_light_ctrl_data.switch_status ==0) return;
		//	osTimerStart(countdown_timer,   MS_TO_TICKS(18*1000)) ;
			osTimerStart(countdown_timer,   MS_TO_TICKS(OFF_3H)) ;
			//倒计时提醒
			light_power_set(0);
			iotalink_light_ctrl_process();
			wlt_light_set_rgbcw(0,0,0,0,0);
			wlt_ms_delay(100);
			light_power_set(1);
			//iotalink_light_ctrl_process();	
			break;
		case HYD_KEY_R3_M://4H
		
			if(	sg_light_ctrl_data.switch_status ==0) return;	
			//osTimerOnce
		//	osTimerStart(countdown_timer,   MS_TO_TICKS(24*1000)) ;
			osTimerStart(countdown_timer,   MS_TO_TICKS(OFF_4H)) ;
			//倒计时提醒
			light_power_set(0);
			iotalink_light_ctrl_process();
			wlt_light_set_rgbcw(0,0,0,0,0);
			wlt_ms_delay(100);
			light_power_set(1);
			//iotalink_light_ctrl_process();	

		
		break;
		case HYD_KEY_R1_R://MODE

			if(	sg_light_ctrl_data.switch_status ==0) return;

			auto_flag=0;
			
			light_mode_set(SCENE_MODE);

			sg_light_ctrl_data.magicunit++;
			if(sg_light_ctrl_data.magicunit>33)sg_light_ctrl_data.magicunit =1; 	
			my_printf("sg_light_ctrl_data.magicunit==%d \n",sg_light_ctrl_data.magicunit);
			light_magicunit_set(sg_light_ctrl_data.magicunit);
			iotalink_light_ctrl_process();
		break;
		case HYD_KEY_R2_R://MUSIC
		
			if(	sg_light_ctrl_data.switch_status ==0) return;
			auto_flag=0;
			light_mode_set(MUSIC_MODE);
			sg_light_ctrl_data.musicunit++;
			if(sg_light_ctrl_data.musicunit>6)sg_light_ctrl_data.musicunit =1;
			
			//iotalink_light_ctrl_process();
			my_printf("sg_light_ctrl_data.musicunit==%d \n",sg_light_ctrl_data.musicunit);
		break;	
		case HYD_KEY_R3_R://W
			if( sg_light_ctrl_data.switch_status ==0) return;

			auto_flag=0;
			write_i++;
			if(write_i>=2)write_i =0;
			light_mode_set(WHITE_MODE);
			light_temper_set(write_list[write_i]);
			//iotalink_light_ctrl_process();
			break;	

		case HYD_KEY_R5_M://COLOR
			if( sg_light_ctrl_data.switch_status ==0) return;

			auto_flag=0;
			color_i++;
			if(color_i>=8)color_i =0;
			light_mode_set(COLOR_MODE);
			light_color_set(color_list[color_i]);
			//iotalink_light_ctrl_process();
			break;
		case HYD_KEY_R4_L://亮度+

			if(	sg_light_ctrl_data.switch_status ==0) return;
				
		 	sg_light_ctrl_data.bright+=10;
		 	if(sg_light_ctrl_data.bright>=100)
		 	{
				sg_light_ctrl_data.bright =100;

				//阈值提醒
				light_power_set(0);
				iotalink_light_ctrl_process();
				
				wlt_light_set_rgbcw(0,0,100,100,100);
				wlt_ms_delay(100);
				light_power_set(1);
				//iotalink_light_ctrl_process();


			}
			
			break;
		case HYD_KEY_R6_L://亮度-

			if(	sg_light_ctrl_data.switch_status ==0) return;
			
			sg_light_ctrl_data.bright-=10;
		 	if(sg_light_ctrl_data.bright>100)
			{
				//阈值提醒
				light_power_set(0);
				iotalink_light_ctrl_process();
				
				wlt_light_set_rgbcw(0,0,100,100,100);
				wlt_ms_delay(100);
				light_power_set(1);
				//iotalink_light_ctrl_process();
				sg_light_ctrl_data.bright =9;
		 	}

			
		break;
		case HYD_KEY_R4_R://速度+

			if(	sg_light_ctrl_data.switch_status ==0) return;
			
			sg_light_ctrl_data.speed+=10;
			if(sg_light_ctrl_data.speed>=100)
			{
				sg_light_ctrl_data.speed =100;
		
				//阈值提醒
				light_power_set(0);
				iotalink_light_ctrl_process();
				
				wlt_light_set_rgbcw(0,0,100,100,100);
				wlt_ms_delay(100);
				light_power_set(1);
				//iotalink_light_ctrl_process();

			}
			light_speed_set(sg_light_ctrl_data.speed);
			
		break;
		case HYD_KEY_R6_R://速度-

			if(	sg_light_ctrl_data.switch_status ==0) return;
				
			sg_light_ctrl_data.speed-=10;
			if(sg_light_ctrl_data.speed>100)
			{
				//阈值提醒
				light_power_set(0);
				iotalink_light_ctrl_process();
				
				wlt_light_set_rgbcw(0,0,100,100,100);
				wlt_ms_delay(100);
				light_power_set(1);
				iotalink_light_ctrl_process();
				
				sg_light_ctrl_data.speed =9;
			}
			light_speed_set(sg_light_ctrl_data.speed);
		break;

		default :
			break;

	}

	iotalink_light_ctrl_process();
}

void iotalink_button_state_set(u8 state)
{
	sg_light_ctrl_data.matter_state = state;
}

/* ---------------- 工具函数 ---------------- */

/* 协议周(1=周日, 2-7=周一~周六) -> 周掩码位(bit0=周一 ... bit6=周日) */
static inline u8 wlt_week_to_bit(u8 week)
{
	if (week == 1) {
		return 6;		/* 周日 */
	}
	if (week >= 2 && week <= 7) {
		return week - 2;	/* 周一~周六 -> bit0~bit5 */
	}
	return 0xFF;			/* 非法值, 不会匹配任何掩码 */
}

/* 条目是否有效: 开关字段合法 + 时间字段合法(空条目全 0xFF, 天然不满足) */
static inline u8 wlt_schedule_entry_valid(const schedule_entry_t *e)
{
	return ((e->onoff == BLE_ONOFF_ON || e->onoff == BLE_ONOFF_OFF) &&
	    e->hour <= 23 && e->min <= 59);
}

u8 wlt_time_is_valid(void)
{
	return time_valid;
}

u8 iotalink_schedule_count(void)
{
	u8 i, cnt = 0;

	for (i = 0; i < SCHEDULE_MAX; i++) {
		if (wlt_schedule_entry_valid(&sg_schedule[i])) {
			cnt++;
		}
	}
	return cnt;
}

/* 定时条目变化后清除触发标志, 允许立刻重新匹配 */
static void wlt_schedule_rearm(void)
{
	memset(sg_schedule_fired, 0, sizeof(sg_schedule_fired));
}

/* 定时数据变化后请求保存: 启动 5s 防抖定时器, 到期后由 flash 任务
 * 擦除整块并依次重写灯光数据 + 定时数据(osTimerStart 重复调用会重启计时) */
static void wlt_schedule_save_request(void)
{
	if (flash_timer != NULL) {
		osTimerStart(flash_timer, MS_TO_TICKS(5000));	// 5 seconds save data to flash
	}
}

/* ---------------- 时间管理 ---------------- */

/* WiFi 连接且 SNTP 同步后, 直接从系统时间(gettimeofday, 由 sntp.c 同步回调
 * settimeofday 写入)取出 UTC 秒, 加 WLT_TZ_OFFSET_MIN 时区偏移后换算成
 * sysdate 的时分秒/星期. */
void wlt_time_sync_from_wifi(void)
{
	struct timeval tv;
	u32 utc_sec;
	u32 days;
	u32 rem;
	u8 weekday;

	if (gettimeofday(&tv, NULL) != 0) {
		return;
	}

	/* UTC 秒 + 时区偏移 -> 本地时间秒(1970-01-01 起算) */
	utc_sec = (u32)tv.tv_sec + (s32)(wlt_tz_offset_min * 60);

	days = utc_sec / 86400;
	rem  = utc_sec % 86400;

	sysdate.hour   = (u8)(rem / 3600);
	sysdate.minute = (u8)((rem % 3600) / 60);
	sysdate.sec    = (u8)(rem % 60);

	/* 1970-01-01 是星期四: weekday = (days + 4) % 7, 0=周日 ... 6=周六.
	 * 协议周编码: 1=周日, 2-7=周一~周六, 故 sysdate.week = weekday + 1 */
	weekday = (u8)((days + 4) % 7);
	sysdate.week = weekday + 1;

	time_src = TIME_SRC_WIFI;
	time_valid = 1;
	wifi_time_synced = 1;	/* 已同步, 允许后续周期校准 */
	wlt_schedule_rearm();	/* 时间跳变后重新武装触发标志 */

	my_printf("wifi time sync: %02u:%02u:%02u week=%u (tz=%dmin)\r\n",
	    sysdate.hour, sysdate.minute, sysdate.sec, sysdate.week,
	    wlt_tz_offset_min);
}

/* BLE 下发时间(帧解析在 wlt_ble_app_control 中完成, 此处只做数据校验与设置) */
void wlt_time_set(u8 hour, u8 min, u8 sec, u8 week)
{
	if (hour > 23 || min > 59 || sec > 59 || week < 1 || week > 7) {
		my_printf("ble time set: invalid %u:%u:%u w%u\r\n",
		    hour, min, sec, week);
		return;
	}

	sysdate.hour = hour;
	sysdate.minute = min;
	sysdate.sec = sec;
	sysdate.week = week;

	time_src = TIME_SRC_BLE;
	time_valid = 1;
	wlt_schedule_rearm();

	my_printf("ble time set: %02u:%02u:%02u week=%u\r\n",
	    hour, min, sec, week);
}

/* ---------------- 时区管理(全球产品: APP 下发, flash 持久化) ---------------- */
/* APP 下发时区偏移(分钟): 校验 -> 更新 -> 保存 flash(5s 防抖) -> 立即重算时间 */
void wlt_tz_offset_set(s16 offset_min)
{
	if (offset_min < -WLT_TZ_MAX_OFFSET_MIN ||
	    offset_min > WLT_TZ_MAX_OFFSET_MIN) {
		my_printf("tz set: invalid %d min\r\n", offset_min);
		return;
	}

	wlt_tz_offset_min = offset_min;
	wlt_schedule_save_request();	/* 与灯光/定时数据一起落 flash */

	/* WiFi(SNTP) 已同步: 立即按新时区重算 sysdate;
	 * 未同步: 只重新武装定时触发标志(sysdate 保持 BLE 原值,
	 * 由 APP 下发新时间或 WiFi 同步后自然校正) */
	if (wifi_time_synced) {
		wlt_time_sync_from_wifi();
	} else {
		wlt_schedule_rearm();
	}

	my_printf("tz set: %d min (%s%02d:%02d)\r\n", offset_min,
	    (offset_min < 0) ? "-" : "+",
	    ((offset_min < 0) ? -offset_min : offset_min) / 60,
	    ((offset_min < 0) ? -offset_min : offset_min) % 60);
}



/* 设备 -> APP 上报当前时间(0x02 子命令格式) */
void wlt_time_report(void)
{
	u8 frame[BLE_FRAME_LEN];

	frame[0] = BLE_FRAME_HEAD;
	frame[1] = BLE_CMD_TIME;
	frame[2] = BLE_SUB_QUERY;
	frame[3] = sysdate.hour;
	frame[4] = sysdate.minute;
	frame[5] = sysdate.sec;
	frame[6] = sysdate.week;
	frame[7] = 0xFF;
	frame[8] = BLE_FRAME_TAIL;

	if (adb_hyd_svc_send(frame, BLE_FRAME_LEN) != 0) {
		my_printf("time report: ble notify fail\r\n");
	}
}

/* ---------------- 定时数据管理 ---------------- */

/* 设备 -> APP 上报一条定时数据(0x03) */
static void wlt_schedule_report_entry(const schedule_entry_t *e)
{
	u8 frame[BLE_FRAME_LEN];

	frame[0] = BLE_FRAME_HEAD;
	frame[1] = BLE_CMD_SCHEDULE;
	frame[2] = BLE_SUB_REPORT;
	frame[3] = e->onoff;
	frame[4] = e->hour;
	frame[5] = e->min;
	frame[6] = e->week_mask;
	frame[7] = 0xFF;
	frame[8] = BLE_FRAME_TAIL;

	adb_hyd_svc_send(frame, BLE_FRAME_LEN);
}

/* APP 查询定时数据: 逐条以 0x03 子命令上报给 APP */
void wlt_schedule_report_all(void)
{
	u8 i;

	for (i = 0; i < SCHEDULE_MAX; i++) {
		if (wlt_schedule_entry_valid(&sg_schedule[i])) {
			wlt_schedule_report_entry(&sg_schedule[i]);
		}
	}
}

/* APP 下发一条定时: 同(开关,时,分)的旧条目被覆盖;
 * week_mask != 0 周循环; week_mask == 0 单次执行(到点执行 1 次后自动删除) */
void wlt_schedule_set(u8 onoff, u8 hour, u8 min, u8 week_mask)
{
	u8 i, free_idx = 0xFF;

	if (onoff != BLE_ONOFF_ON && onoff != BLE_ONOFF_OFF) {
		my_printf("schedule set: bad onoff 0x%02x\r\n", onoff);
		return;
	}
	if (hour > 23 || min > 59) {
		my_printf("schedule set: bad time\r\n");
		return;
	}

	/* 先查重: 同(开关,时,分)的条目直接覆盖; 同时记录一个空位 */
	for (i = 0; i < SCHEDULE_MAX; i++) 
	{
		if (!wlt_schedule_entry_valid(&sg_schedule[i])) {
			if (free_idx == 0xFF) {
				free_idx = i;	/* 记录空位 */
			}
			continue;
		}
		if (sg_schedule[i].onoff == onoff)
		 	// && sg_schedule[i].hour == hour 
			// && sg_schedule[i].min == min) 
		{
			free_idx = i;		/* 命中同参数条目, 覆盖 */
			break;
		}
	}

	if (free_idx == 0xFF) {
		my_printf("schedule set: table full\r\n");
		return;
	}

	if(week_mask & 0x80)
	{
		sg_schedule[free_idx].enable = 0x01;	/* bit7=1 schedule anable */
		week_mask &= 0x7F;	/* bit7=1 schedule anable, reserved week mask data week1-7*/
	}else{
		sg_schedule[free_idx].enable = 0x00;	/* bit7=0 schedule disable */
	} 

	sg_schedule[free_idx].onoff = onoff;
	sg_schedule[free_idx].hour = hour;
	sg_schedule[free_idx].min = min;
	sg_schedule[free_idx].week_mask = week_mask;

	wlt_schedule_rearm();
	wlt_schedule_save_request();
	my_printf("schedule set: onoff=0x%02x %02u:%02u mask=0x%02x(%s), total %u\r\n",
	    onoff, hour, min, week_mask,
	    (week_mask == 0) ? "once" : "weekly", iotalink_schedule_count());
}

/* ---------------- 1s 定时器: 计时 + 匹配执行 ---------------- */

/* 秒 -> 分 -> 时 -> 周进位 */
static void runsysdate(void)
{
	sysdate.sec++;
	if (sysdate.sec >= 60) {
		sysdate.sec = 0;
		sysdate.minute++;
		if (sysdate.minute >= 60) {
			sysdate.minute = 0;
			sysdate.hour++;
			if (sysdate.hour >= 24) {
				sysdate.hour = 0;
				sysdate.week++;
				if (sysdate.week > 7) {
					sysdate.week = 1;
				}
			}
		}
	}

	my_printf("system time: %02u:%02u:%02u\r\n", sysdate.hour, sysdate.minute, sysdate.sec);
}

/* 遍历定时表, 到点执行开/关灯:
 *  - 周循环条目(week_mask != 0): 匹配 时+分+今日bit, 同一分钟内只触发一次;
 *  - 单次条目(week_mask == 0): 只匹配 时+分, 执行 1 次后立即删除该条并保存 */
static void wlt_schedule_check(void)
{
	u8 i;
	u8 today_bit = wlt_week_to_bit(sysdate.week);

	if (today_bit == 0xFF) {
		return;		/* 星期数据非法 */
	}

	for (i = 0; i < SCHEDULE_MAX; i++) 
	{
		schedule_entry_t *e = &sg_schedule[i];

		if (!wlt_schedule_entry_valid(e)) 
		{
			continue;	/* 空条目 */
		}

		if(e->enable != 0x01)
		{
			continue;	/* 条目未启用 */
		}

		if (e->hour == sysdate.hour && e->min == sysdate.minute) 
		{
			if (e->week_mask == 0) 
			{
				/* 单次定时: 不判断星期, 执行 1 次后删除 */
				my_printf("schedule[%u] fire once: %s %02u:%02u\r\n", i,
				    (e->onoff == BLE_ONOFF_ON) ? "ON" : "OFF",
				    e->hour, e->min);

				if (e->onoff == BLE_ONOFF_ON) 
				{
					light_power_set(1);	/* 定时开灯 */
				} else {
					light_power_set(0);	/* 定时关灯 */
				}
				iotalink_light_ctrl_process();

				/* 删除该条并保存 flash */
				memset(e, 0xFF, sizeof(*e));
				sg_schedule_fired[i] = 0;
				wlt_schedule_save_request();
				continue;
			}

			/* 周循环: 需今日 bit 命中 */
			if (e->week_mask & (1 << today_bit)) 
			{
				if (sg_schedule_fired[i]) {
					continue;	/* 本分钟已触发过 */
				}
				sg_schedule_fired[i] = 1;

				my_printf("schedule[%u] fire: %s %02u:%02u\r\n", i,
				    (e->onoff == BLE_ONOFF_ON) ? "ON" : "OFF",
				    e->hour, e->min);

				if (e->onoff == BLE_ONOFF_ON) 
				{
					light_power_set(1);	/* 定时开灯 */
				} else {
					light_power_set(0);	/* 定时关灯 */
				}
				iotalink_light_ctrl_process();
			}
		} else {
			/* 离开触发时刻后重新武装, 等待下次触发 */
			sg_schedule_fired[i] = 0;
		}
	}
}

/* 1s 周期定时器回调: sysdate 计时 + 定时任务匹配执行 */
void onoff_timer_cb(void *arg)
{
	static u16 wifi_sync_cnt = 0;
	static u8 sntp_started = 0;

	/* WiFi 拿到 IP 后自动配置并启动 SNTP(ntp.aliyun.com/time.aws.com), 只执行一次.
	 * 同步成功回调(iotalink_control.c 中 wlt_sntp_sync_cb)会 settimeofday
	 * 写入系统时间并调用 wlt_time_sync_from_wifi() 校准 sysdate.
	 * Ayla 云的 SNTP 启动已禁用(al_net_sntp_start 直接返回失败),
	 * 不会覆盖本模块注册的同步回调. */
	if (!sntp_started && iotalink_wifi_is_connected()) {
		iotalink_sntp_start();
		sntp_started = 1;
	}

	/* WiFi(SNTP) 时间同步后定期校准:
	 * 同步成功立刻校准一次, 之后每 10 分钟校准一次, 修正软件定时器漂移.
	 * 注: WiFi 时间优先级高于 BLE 设置的时间 */
	if (wifi_time_synced) {
		if (wifi_sync_cnt == 0 || wifi_sync_cnt >= 600) {
			wifi_sync_cnt = 1;
			wlt_time_sync_from_wifi();
		}
		wifi_sync_cnt++;
	}

	runsysdate();			/* 系统时间秒++ */

	if (time_valid) {
		wlt_schedule_check();	/* 定时开/关灯匹配 */
	}
}




