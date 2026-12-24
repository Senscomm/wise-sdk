

// 注：此处需根据实际使用的WiFi芯片SDK补充SPI硬件驱动头文件（如spi.h、delay.h等）
// 示例假设SDK提供spi_master_init、spi_master_send、delay_us、delay_ms函数
#include <cmsis_os.h>

#include "scm_spi.h"

#include "hal/timer.h"
#include "hal/io.h"
#include <string.h>

#include "iotalink_control.h"



//#define WS2812_LOGIC_1 0xF0  /// 150*4 + 150*4 = 600ns + 600ns
#if 1
#define WS2812_LOGIC_1 0xFC  /// 150*6 + 150*2 = 900ns + 300ns 1111 1100
#define WS2812_LOGIC_0 0xC0  /// 150*2 + 150*6 = 300ns + 900ns 1100 0000
#else

#define WS2812_LOGIC_1 0x03  /// 150*6 + 150*2 = 900ns + 300ns 0000 0011
#define WS2812_LOGIC_0 0x3F/// 150*2 + 150*6 = 300ns + 900ns   0011 1111

#endif
#define WS2812_PIXEL_NUM        36 // 36个WS2812B灯珠，每个IC控制1个LED

#define SPI_4BIT_CONVERT_TO_WS2812_1BIT (1)
#if SPI_4BIT_CONVERT_TO_WS2812_1BIT
#define WS2812_PIXEL_SPI_BYTES  12
#define WS2812_LOGIC_0_4BIT 0x8
#define WS2812_LOGIC_1_4BIT 0xE
#else
#define WS2812_PIXEL_SPI_BYTES  24
#endif

#define WS2812_SPI_TIMEOUT_MS 3000 /// 1s max. delay for SPI blocking I/O
#define SPI2_IDX 2

///#include "iotalink.h"

// 静态SPI发送缓冲区：WS2812_PIXEL_NUM个像素点 × 24字节/像素点
static uint8_t __attribute__((section(".dma_buffer"))) g_ws2812_spi_buf[WS2812_PIXEL_NUM * WS2812_PIXEL_SPI_BYTES] = {0};

typedef struct ws2812_pixel
{
	unsigned char red;
	unsigned char green;
	unsigned char blue;
	
} ws2812_pixel_t;

//uint8_t rgb_colorful_values[20][3];
extern u8 rgb_colorful_values[36+1][3];

#define SPI_EVENT_DEMO_ENABLE	(1)
#if SPI_EVENT_DEMO_ENABLE
#define SPI_EVENT_QUEUE_DEPTH	(15)
bool g_spi_event_handle_state = false;
xQueueHandle g_spi_tx_evt_q = (xQueueHandle)NULL;
struct spi_event
{
    uint8_t type;
	ws2812_pixel_t rgb[WS2812_PIXEL_NUM];
};

void spi_event_post(const struct spi_event * event)
{
    BaseType_t status;

    status = xQueueSend(g_spi_tx_evt_q, event, 10);
    if (!status) {
        // log_put(LOG_ERR "Failed to post event to app task event queue");
		printf("Failed to post event to app task event queue!\n");
    }
}

static void spi_event_build()
{
	struct spi_event evt;
	evt.type = 120;
	for (uint8_t pixel_idx = 0; pixel_idx < WS2812_PIXEL_NUM; pixel_idx++) {
		// 实现1:3映射，将前12个像素的颜色数据复制到36个灯珠
		// uint8_t original_idx = pixel_idx / 3;
		uint8_t original_idx = pixel_idx;
		evt.rgb[pixel_idx].red = rgb_colorful_values[original_idx][0];
		evt.rgb[pixel_idx].green = rgb_colorful_values[original_idx][1];
		evt.rgb[pixel_idx].blue = rgb_colorful_values[original_idx][2];
	}
	spi_event_post(&evt);
}

static void spi_evt_run_demo(void);
#endif


/**
 * @brief 初始化硬件SPI（按WS2812时序要求配置）
 * @return 0：初始化成功；非0：初始化失败
 */
int ws2812_spi_init(void) {
    
/*
	scm_spi_cfg spi_cfg = {0};

    // 1. 配置SPI基础参数（符合文档6.1节硬件SPI要求）
    spi_cfg.role = SCM_SPI_ROLE_MASTER;          // 主机模式
    spi_cfg.mode = SCM_SPI_MODE_0;               // SPI模式0（CPOL=0，CPHA=0）
    spi_cfg.clk_freq = WS2812_SPI_CLK_FREQ;  // 8MHz时钟（文档指定）
    spi_cfg.bit_order = SPI_BIT_ORDER_MSB;   // 高位先发（匹配WS2812 24bit数据顺序）
    spi_cfg.data_width = SPI_DATA_WIDTH_8BIT;// 8bit数据宽度（单个SPI字节对应WS2812 1bit）
    spi_cfg.dma_en = 1;                      // 开启DMA（避免CPU阻塞，确保发送稳定，文档建议硬件SPI稳定）

    // 2. 初始化SPI硬件
    if (spi_master_init(SPI_NUM_0, &spi_cfg) != 0) {
        return -1; // SPI初始化失败
    }
*/
	static struct scm_spi_cfg scm_cli_spi_cfg = {
		.role = SCM_SPI_ROLE_MASTER,
		.mode = SCM_SPI_MODE_0,
		.data_io_format = SCM_SPI_DATA_IO_FORMAT_SINGLE,
		.data_unit = SCM_SPI_DATA_UNIT_DW,
//		.data_unit = SCM_SPI_DATA_UNIT_BYTE,

		.bit_order = SCM_SPI_BIT_ORDER_MSB_FIRST,
		.slave_extra_dummy_cycle = SCM_SPI_DUMMY_CYCLE_NONE,
		.master_cs_bitmap = 0,
		.clk_src = SCM_SPI_CLK_SRC_XTAL, /// SCM_SPI_CLK_SRC_PLL
#if SPI_4BIT_CONVERT_TO_WS2812_1BIT
		/* 计算方式 */
		.clk_div_2mul = 6,
#else
		.clk_div_2mul = 3, // SCLK= SRC/(clk_div_2mul*2) = 40/6 = 6.7MHz, 1 cycle=150ns 0==> 1100 0000, 1==>1111 1111
#endif
		.dma_en = 1,
	};




#if 0		
	u32 v = readl(0xf0700028);
	v &= ~(0xF << 4);
	v |= (0x5 << 4);
	writel(v, 0xf0700028); // GPIO17 = 5, configure as SPI2_DAT0
	printf("GPIO pinmux=0x%x\n", v);

	v = readl(0xf0700010);
	v |= (0x1 << 17);
	writel(v, 0xf0700010); // GPIO17 output enabled
	printf("GPIO OEN=0x%x\n", v);
#endif

	scm_spi_init(SPI2_IDX);

	scm_spi_configure(SPI2_IDX, &scm_cli_spi_cfg, NULL, NULL);

//	scm_spi_slave_set_rx_buf(1, sl_rx_buf, TEST_MSG_SIZE);


    printf("WS2812 SPI init success, WS2812_PIXEL_NUM:%d\n", WS2812_PIXEL_NUM);
    printf("Note: Ensure 3.3V->5V level shifter and hot-plug resistor are connected.\n");

#if SPI_EVENT_DEMO_ENABLE
	spi_evt_run_demo();
#endif
    return 0;
}

/**
 * @brief 将RGB像素数组转换为WS2812所需的SPI发送缓冲区
 * @param pixels：输入RGB像素数组（长度需等于WS2812_PIXEL_NUM）
 * @param spi_buf：输出SPI发送缓冲区（长度需≥WS2812_PIXEL_NUM×WS2812_PIXEL_SPI_BYTES）
 */
 	
void ws2812_rgb_to_spi(const ws2812_pixel_t *pixels, uint8_t *spi_buf)
{
    if (pixels == NULL || spi_buf == NULL) {
        return;
    }

    uint32_t buf_idx = 0;

	int bright = light_bright_get();
	
	///printf("bright %d \n",bright);
	if(MATTER_MODE == light_mode_get())bright=100;
	
    for (uint16_t pixel_idx = 0; pixel_idx < WS2812_PIXEL_NUM; pixel_idx++)
	{
        const ws2812_pixel_t *curr_pixel = &pixels[pixel_idx];



#if 0 //GRB  5V 调试
#if SPI_4BIT_CONVERT_TO_WS2812_1BIT
		for (int8_t bit = 7; bit >= 0; bit -= 2) {
			uint8_t high_bit  = (bright*(curr_pixel->greenr)/100 & (1 << bit)) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
			uint8_t low_bit  =	(bright*(curr_pixel->greenr)/100 & (1 << (bit - 1))) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
			spi_buf[buf_idx++] = (high_bit << 4) | low_bit;
		}
		for (int8_t bit = 7; bit >= 0; bit -= 2) {
			uint8_t high_bit  = (bright*(curr_pixel->red)/100 & (1 << bit)) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
			uint8_t low_bit  =	(bright*(curr_pixel->red)/100 & (1 << (bit - 1))) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
			spi_buf[buf_idx++] = (high_bit << 4) | low_bit;
		}
		for (int8_t bit = 7; bit >= 0; bit -= 2) {
			uint8_t high_bit  = (bright*(curr_pixel->blue)/100 & (1 << bit)) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
			uint8_t low_bit  =	(bright*(curr_pixel->blue)/100 & (1 << (bit - 1))) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
			spi_buf[buf_idx++] = (high_bit << 4) | low_bit;
		}
#else

	for (int8_t bit = 7; bit >= 0; bit--)
	{
		spi_buf[buf_idx++] = (bright*(curr_pixel->green)/100 & (1 << bit)) ? WS2812_LOGIC_1 : WS2812_LOGIC_0;
	}
	// 2. 处理红色分量（G7~G0，高位先发，文档5.2节24bit数据结构）
	for (int8_t bit = 7; bit >= 0; bit--) 
	{
		spi_buf[buf_idx++] = (bright*(curr_pixel->red )/100& (1 << bit)) ? WS2812_LOGIC_1 : WS2812_LOGIC_0;
	}
	
	// 3. 处理蓝色分量（B7~B0，高位先发，文档5.2节24bit数据结构）
	for (int8_t bit = 7; bit >= 0; bit--)
	{
		spi_buf[buf_idx++] = (bright*(curr_pixel->blue )/100& (1 << bit)) ? WS2812_LOGIC_1 : WS2812_LOGIC_0;
	}

#endif

		
#else	//RBG  落地灯

#if SPI_4BIT_CONVERT_TO_WS2812_1BIT
	// WS2812B标准颜色顺序：GRB
	// 1. 处理绿色分量
	for (int8_t bit = 7; bit >= 0; bit -= 2) {
		uint8_t high_bit  = (bright*(curr_pixel->green)/100 & (1 << bit)) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
		uint8_t low_bit  =  (bright*(curr_pixel->green)/100 & (1 << (bit - 1))) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
		spi_buf[buf_idx++] = (high_bit << 4) | low_bit;
	}
	// 2. 处理红色分量
	for (int8_t bit = 7; bit >= 0; bit -= 2) {
		uint8_t high_bit  = (bright*(curr_pixel->red)/100 & (1 << bit)) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
		uint8_t low_bit  =  (bright*(curr_pixel->red)/100 & (1 << (bit - 1))) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
		spi_buf[buf_idx++] = (high_bit << 4) | low_bit;
	}
	// 3. 处理蓝色分量
	for (int8_t bit = 7; bit >= 0; bit -= 2) {
		uint8_t high_bit  = (bright*(curr_pixel->blue)/100 & (1 << bit)) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
		uint8_t low_bit  =  (bright*(curr_pixel->blue)/100 & (1 << (bit - 1))) ? WS2812_LOGIC_1_4BIT : WS2812_LOGIC_0_4BIT;
		spi_buf[buf_idx++] = (high_bit << 4) | low_bit;
	}
#else
	// WS2812B标准颜色顺序：GRB
	// 1. 处理绿色分量
	for (int8_t bit = 7; bit >= 0; bit--)
	{
		spi_buf[buf_idx++] = (bright*(curr_pixel->green)/100 & (1 << bit)) ? WS2812_LOGIC_1 : WS2812_LOGIC_0;
	}
	// 2. 处理红色分量
	for (int8_t bit = 7; bit >= 0; bit--) 
	{
		spi_buf[buf_idx++] = (bright*(curr_pixel->red )/100& (1 << bit)) ? WS2812_LOGIC_1 : WS2812_LOGIC_0;
	}
	
	// 3. 处理蓝色分量
	for (int8_t bit = 7; bit >= 0; bit--)
	{
		spi_buf[buf_idx++] = (bright*(curr_pixel->blue )/100& (1 << bit)) ? WS2812_LOGIC_1 : WS2812_LOGIC_0;
	}

#endif

#endif
    }
}


/**
 * @brief 发送SPI数据到WS2812，刷新灯带显示
 * @param spi_buf：SPI发送缓冲区（已通过ws2812_rgb_to_spi转换）
 * @return 0：发送成功；非0：发送失败
 */
int ws2812_spi_send( uint8_t *spi_buf) {
	int ret;
    if (spi_buf == NULL) 
	{
        return -1;
    }

    // 1. 计算SPI发送数据长度
    uint32_t send_len = WS2812_PIXEL_NUM * WS2812_PIXEL_SPI_BYTES;
	//uint32_t send_dw_len = send_len >> 2; // send_len/4

	//if (send_len % 4) send_dw_len += 1;

	// debug for spi tx fail real reason!
	ret = scm_spi_master_tx(SPI2_IDX , 0 , spi_buf, send_len, WS2812_SPI_TIMEOUT_MS);
	if (ret) {
		printf("WS2812 spi master tx error %x\n", ret);
		return -2;
	}


    // 3. 发送复位信号（≥280us低电平，文档5.1节RESET码要求）
  //  sys_usleep(WS2812_RESET_DELAY_US);


    return 0;
}

/**
 * @brief 测试函数：实现流水灯效果（验证驱动正确性）
 * @param cycle_ms：流水灯切换周期（建议≥200ms，避免闪烁过快）
 */
void ws2812_test_run(uint32_t cycle_ms)
{
    ws2812_pixel_t pixels[WS2812_PIXEL_NUM] = {0}; // 初始化所有像素为黑色（RGB：0,0,0）

    printf("WS2812 test start! Cycle: %d ms\n", cycle_ms);

    while (1)
	{
        // 循环点亮每个像素点（红色，RGB：255,0,0）
        for (uint16_t rgb_idx = 0; rgb_idx < WS2812_PIXEL_NUM; rgb_idx++) 
		{
            // 1. 重置所有像素为黑色
            memset(pixels, 0, sizeof(pixels));
            // 2. 点亮当前索引的像素点（红色）
            pixels[rgb_idx].red = 255;
            pixels[rgb_idx].green = 0;
            pixels[rgb_idx].blue = 0;

            // 3. RGB数据转换为SPI缓冲区
            ws2812_rgb_to_spi(pixels, g_ws2812_spi_buf);
			//printf("send spi buffer\n");

			wlt_light_set_cw(0,rgb_idx*10);

            // 4. 发送SPI数据，刷新显示
            if (ws2812_spi_send(g_ws2812_spi_buf) != 0)
			{
				
				udelay(cycle_ms*1000);///sys_msleep(cycle_ms);
                continue;
            }
            // 5. 保持当前状态，等待下一次切换
            udelay(cycle_ms*1000); ///sys_msleep(cycle_ms);
        }
    }
}

// 主函数示例（可根据实际SDK入口函数调整）

int wlt_ws2812_test(void)
{
	wlt_pwm_timer_init();

    // 1. 初始化WS2812 SPI驱动
    if (ws2812_spi_init() != 0) 
	{
        printf("WS2812 init failed! Exit.\n");
       // while (1);
    }

    // 2. 运行流水灯测试（周期300ms）
 //	ws2812_test_run(300);

    return 0;
}

//发送 RGB_LED_NUM 个一整串数据包

void wlt_ms_delay( int ms)
{

	udelay(ms*1000);

}



#include "scm_timer.h"

 /**************************************************** pwm ***********************************************************/
 
 /*
#ifdef CONFIG_USE_TIMER0_PWM
		 
		 pinmap(15, "timer.0", "pwm0",	0),
		 pinmap(16, "timer.0", "pwm1",	0),
		 pinmap(17, "timer.0", "pwm2",	0),
		 pinmap(18, "timer.0", "pwm3",	0),
#endif
	 
#ifdef CONFIG_USE_TIMER1_PWM	
		 pinmap(19, "timer.1", "pwm0",	0),
		 pinmap(20, "timer.1", "pwm1",	0),
#endif
 */
   
   typedef enum
   {
	   LED_PWM_CH_0,
	   LED_PWM_CH_1,
	   LED_PWM_CH_2,
	   LED_PWM_CH_3,
	   LED_PWM_CH_MAX,
   }E_LED_PWM_CHANNEL;
	   
#define LED_PWM_CYCLE 1000
 
#define USE_PWM_NUM 1


static struct scm_timer_cfg ledc_config[USE_PWM_NUM];


 int wlt_pwm_timer_init(void)
{

	int ret;

	//if(USE_PWM_NUM<=2)
	{
		for(int ch = 0 ; ch< USE_PWM_NUM ;ch++)
		{
			
			ledc_config[ch].mode = SCM_TIMER_MODE_PWM;
			ledc_config[ch].intr_en = 0;
			ledc_config[ch].data.pwm.high =LED_PWM_CYCLE ;
			ledc_config[ch].data.pwm.low  = LED_PWM_CYCLE;
			ledc_config[ch].data.pwm.park = 0;

	//只先使用timer 0
			scm_timer_configure(SCM_TIMER_IDX_0, ch, &ledc_config[ch], NULL, NULL);
			if (ret)
			{
				printf("timer start error = %x\n", ret);
			}
			else printf("pwm  start success = %x\n", ret);
			scm_timer_start(SCM_TIMER_IDX_0, ch);
		}

	}
	

	return 0;
}
	

void wlt_led_pwm_set_duty(E_LED_PWM_CHANNEL ch, u8 duty)
{
    if(duty >= 100)
	{
        duty = 99;
    }
    u16 new_high = LED_PWM_CYCLE * duty / 100;
    u16 new_low = LED_PWM_CYCLE - new_high;
	
    // 如果占空比没有变化且timer正在运行，则不重新配置（避免闪烁）
    if (ledc_config[ch].data.pwm.high == new_high && 
        ledc_config[ch].data.pwm.low == new_low &&
        duty > 0) {
        return;
    }
    
    ledc_config[ch].data.pwm.high = new_high;
    ledc_config[ch].data.pwm.low = new_low;
	
    // printf(" ch : %d ,higt : %d , low : %d \n",ch ,ledc_config[ch].data.pwm.high , ledc_config[ch].data.pwm.low);  
    scm_timer_stop(SCM_TIMER_IDX_0,ch);
    // SCM_INFO_LOG(TAG,"TIMER PWM channel %d set duty = %d", ch, duty);
    if(duty > 0)
	{
        int ret = scm_timer_configure(SCM_TIMER_IDX_0, ch, &ledc_config[ch], NULL, NULL);
        if (ret)
		{
            printf("TIMER PWM channel %d configure error = %x", ch, ret);
        } 
		else 
        {            /* Start the TIMER */
            scm_timer_start(SCM_TIMER_IDX_0,ch);
        }
    }

}

//pwm 冷暖输出
void wlt_light_set_cw(u16 cold, u16 warm)
{	
	
	if ((cold!=0)||(warm!=0))//(sg_light_ctrl_data.mode == 0)&&
	{

		wlt_led_pwm_set_duty(0,warm);
		printf("  cw_warm %d   rrrr \n ",warm);
		rgbsingleColor(cold,cold,cold);	
		rgb_value_sync();
	}

}

void rgb_value_sync(void)
{
#if SPI_EVENT_DEMO_ENABLE
	if (g_spi_event_handle_state) {
		spi_event_build();
	} else {
		// 创建临时缓冲区，实现1:3映射
		ws2812_pixel_t expanded_pixels[WS2812_PIXEL_NUM];
		for (uint8_t pixel_idx = 0; pixel_idx < WS2812_PIXEL_NUM; pixel_idx++) {
			// 实现1:3映射，将前12个像素的颜色数据复制到36个灯珠
			// uint8_t original_idx = pixel_idx / 3;
			uint8_t original_idx = pixel_idx;
			expanded_pixels[pixel_idx].red = rgb_colorful_values[original_idx][0];
			expanded_pixels[pixel_idx].green = rgb_colorful_values[original_idx][1];
			expanded_pixels[pixel_idx].blue = rgb_colorful_values[original_idx][2];
		}
		ws2812_rgb_to_spi(expanded_pixels, g_ws2812_spi_buf);
		ws2812_spi_send(g_ws2812_spi_buf);
	}
#else
	// 创建临时缓冲区，实现1:3映射
	ws2812_pixel_t expanded_pixels[WS2812_PIXEL_NUM];
	for (uint8_t pixel_idx = 0; pixel_idx < WS2812_PIXEL_NUM; pixel_idx++) {
		// 实现1:3映射，将前12个像素的颜色数据复制到36个灯珠
		uint8_t original_idx = pixel_idx / 3;
		expanded_pixels[pixel_idx].red = rgb_colorful_values[original_idx][0];
		expanded_pixels[pixel_idx].green = rgb_colorful_values[original_idx][1];
		expanded_pixels[pixel_idx].blue = rgb_colorful_values[original_idx][2];
	}
	ws2812_rgb_to_spi(expanded_pixels, g_ws2812_spi_buf);
	ws2812_spi_send(g_ws2812_spi_buf);
#endif
}




void wlt_light_set_rgbcw (unsigned short cold, unsigned short warm,unsigned short red, unsigned short green,unsigned short blue)
{

	if ((cold!=0)||(warm!=0))//(sg_light_ctrl_data.mode == 0)&&
	{
	//	warm = warm* light_bright_get()/100;

		int light   =light_bright_get();
	
		/* warm 为色温值(暖光占比), 直接传; 亮度在函数内统一乘, 上层不预乘 */
		u8 cw_warm = warm* light/100;      /* 暖光 PWM = 色温值 × 亮度 */

		wlt_led_pwm_set_duty(0,cw_warm);
//		printf("   warm %d	 \n  " ,cw_warm);

		/* 冷光混光(参考平安灯): cold(冷光占比) × 亮度 = rgb_pct,
		 * 按 255/255/255 基准系数转 R/G/B(正白), 蓝通道三次方衰减(靠近暖光更快灭),
		 * 结果传给 rgbsingleColor. 注意 C 的 '^' 是异或, 故用乘法代替幂. */
		{
			u16 rgb_pct = (u16)cold * (u16)light / 100u;
			u16 r_out   = (255u * rgb_pct + 50u) / 100u;
			u16 g_out   = (255u * rgb_pct + 50u) / 100u;
			u16 b_pct, b_out;

			/* 蓝光衰减策略:
			 * - 纯冷光(warm==0, 如 BLE 1D 05 02 W白灯 / Matter 最冷色温):
			 *   蓝光与 R/G 同比例线性衰减, R:G:B 恒为 255:255:255,
			 *   调亮度时色温不漂移(即"下发 1D 05 02 时蓝光不衰减").
			 * - 冷暖混光(warm>0, WCT/CT 平安灯算法):
			 *   保留三次方衰减, 靠近暖光时蓝通道更快熄灭. */
			if (warm == 0) {
				b_pct = rgb_pct;
			} else {
				b_pct = (u16)(((u32)rgb_pct * rgb_pct * rgb_pct + 50u) / (100u * 100u));
			}
			b_out = (255u * b_pct + 50u) / 100u;

			if (r_out > 255u) r_out = 255u;
			if (g_out > 255u) g_out = 255u;

			rgbsingleColor((unsigned char)r_out, (unsigned short)g_out, (unsigned char)b_out);
		}
		rgb_value_sync();
	}

	else 
	{
		wlt_led_pwm_set_duty(0,0);
	
		rgbsingleColor(red, green ,blue);
		rgb_value_sync();
	}
	



}



void matter_wlt_light_set_rgbcw(unsigned short cold, unsigned short warm,unsigned short red, unsigned short green,unsigned short blue)
{


	light_power_set(1);
	light_mode_set(MATTER_MODE);
	
	iotalink_light_ctrl_process();

	if ((cold!=0)||(warm!=0))//(sg_light_ctrl_data.mode == 0)&&
	{

		

		u8 cw_cold = cold * 100/1024;
		u8 cw_warm = warm * 100/1024;	

		wlt_led_pwm_set_duty(0,cw_warm);
		printf(" cw_warm %d   \n " ,cw_warm);
		rgbsingleColor(cw_cold,cw_cold,cw_cold);	
		rgb_value_sync();
		
		cwrgb_target_val_set (cw_cold, cw_warm ,0 , 0,0);

		
	}
	else 
	{

		//light_mode_set(COLOR_MODE);
		
		wlt_led_pwm_set_duty(0,0);
		u8 rgb_red  =  red * 255/1024;
		u8 rgb_green = green * 255/1024;	
		u8 rgb_blue  = blue* 255/1024;		
		rgbsingleColor(rgb_red, rgb_green ,rgb_blue);
		rgb_value_sync();

		cwrgb_target_val_set (0, 0 ,rgb_red , rgb_green,rgb_blue);
	}
	




}

void matter_wlt_light_set_rgbcw_2(uint16_t red, uint16_t green, uint16_t blue, uint16_t cold, uint16_t warm)
{
    light_power_set(1);
    light_mode_set(MATTER_MODE);
    iotalink_light_ctrl_process();

    if ((cold != 0) || (warm != 0)) {
        wlt_led_pwm_set_duty(0, warm);
        printf("WLT SET CW: %u|%u.\n", cold, warm);
        rgbsingleColor(cold, cold, cold);
        rgb_value_sync();
        cwrgb_target_val_set (cold, warm, 0, 0, 0);
    } else {
        wlt_led_pwm_set_duty(0,0);
        rgbsingleColor(red, green ,blue);
        rgb_value_sync();
		printf("WLT SET RGB: %u|%u|%u.\n", red, green, blue);
        cwrgb_target_val_set (0, 0, red, green, blue);
    }
}

/* SPI send by event */
#if SPI_EVENT_DEMO_ENABLE
void spi_event_dispatch(struct spi_event * event)
{
	ws2812_rgb_to_spi(event->rgb, g_ws2812_spi_buf);
	ws2812_spi_send(g_ws2812_spi_buf);
}

void spi_event_dispatch_handle()
{
	struct spi_event event;

	while (1) {
		BaseType_t eventReceived = xQueueReceive(g_spi_tx_evt_q, &event, pdMS_TO_TICKS(10));
		while (eventReceived == pdTRUE) {
			spi_event_dispatch(&event);
			eventReceived = xQueueReceive(g_spi_tx_evt_q, &event, 0);
		}
	}
}

static void spi_evt_run_demo(void)
{
	g_spi_tx_evt_q = xQueueCreate(SPI_EVENT_QUEUE_DEPTH, sizeof(struct spi_event));
	assert(g_spi_tx_evt_q != NULL);

	osThreadAttr_t attr = {
		.name 		= "spi-evt-demo",
		.stack_size = 1024,
		.priority 	= osPriorityNormal,
	};

	if (osThreadNew(spi_event_dispatch_handle, NULL, &attr) == NULL) {
		printf("spi_evt_run_demo start failed\n");
		g_spi_event_handle_state = false;
		return;
	}
	g_spi_event_handle_state = true;
}
#endif
