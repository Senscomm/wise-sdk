#include "iotalink_ws2812.h"
#include <lwip/sys.h>
#include "wise_wifi.h"
#include "wise_wifi_types.h"
#include "wise_system.h"
#include "scm_gpio.h"
#include "scm_timer.h"
#include "iotalink_control.h"

// PWM通道枚举（与 wlt_ws2812_spi.c 中定义一致）
typedef enum
{
	LED_PWM_CH_0,
	LED_PWM_CH_1,
	LED_PWM_CH_2,
	LED_PWM_CH_3,
	LED_PWM_CH_MAX,
}E_LED_PWM_CHANNEL;

// 声明 wlt_led_pwm_set_duty 函数（定义在 wlt_ws2812_spi.c）
extern void wlt_led_pwm_set_duty(E_LED_PWM_CHANNEL ch, u8 duty);


#define magic_color_gpio  24  //焕彩接口 

light_color_mode_e ws_light_color_mode;

//实际输出数组数据 后面可改成动态申请！！！！
u8 rgb_colorful_values[36+1][3] = { 0 };

u16  RGB_LED_NUM = 36;//灯珠数量--》app下发可调
//#define  RGB_LED_NUM  10 	//灯珠数量固定

u16  RGB_LED_NUM_INCREASE= 36;//灯珠数量--》app下发可调 至少30

unsigned char magic_rate=50;
unsigned char default_magic_rate=5;

unsigned char r, g, b; 
unsigned short hue;

static unsigned char sr[90]={0}; //颜色参数可调节
static unsigned char sg[90]={0};
static unsigned char sb[90]={0};

static unsigned char sr_bk[90]={0}; //颜色参数可调节
static unsigned char sg_bk[90]={0};
static unsigned char sb_bk[90]={0};
 
static unsigned short sh[90]={0};
static unsigned char  ss[90]={0};
static unsigned char  sv[90]={0};
//解决同类型不同模式重置初始化
static unsigned short  mode_i;
static unsigned short  mode_j;
static unsigned short  mode_k;

extern bool LOCAL_MAGIC_MODE;

//幻彩场景结构
MAGIC_SCENE_DATA_T MAGIC_SCENE_DATA={0};//幻彩场景结构
MAGIC_RGB_T  magic_rgb_relax[80]={0};

// 场景重置标记
static bool scene_reset_flag = false;

// 	云端或面板控制参数
extern light_ctrl_data_t sg_light_ctrl_data;


void iotalink_ws2812_gpio_init(void)
{
	printf("-----iotalink_ws2812_gpio_init!-------\n");
	scm_gpio_configure(magic_color_gpio,SCM_GPIO_PROP_OUTPUT);
	scm_gpio_write(magic_color_gpio,0);

}

#define  SDA_L 	 (*( (volatile unsigned int *) (0xF0700014)))&= (unsigned int)~(1<<magic_color_gpio)		 
#define  SDA_H 	( *( (volatile unsigned int *) (0xF0700014)))|= (1<<magic_color_gpio)


 void rgb_send_package(unsigned char R, unsigned char G, unsigned char B)
 {
	 unsigned int led_color = 0;
	 unsigned char i = 24;//先发高位 
	 
	led_color = (unsigned int)G << 16;
	led_color |= (unsigned int)R << 8;
	led_color |= (unsigned int)B;    
	
	 while (i)
	 {
		i--;
		if ((led_color >> i) & 0x1)
        {
			 SDA_H;//电平翻转180ns
			 iotalink_delay_100ns();		 
			 iotalink_delay_100ns();
			 iotalink_delay_100ns();
			 iotalink_delay_100ns(); 
			 iotalink_delay_100ns();
			 iotalink_delay_100ns();
			 iotalink_delay_100ns(); 
			 iotalink_delay_100ns();		 
			 SDA_L; 
			 iotalink_delay_100ns(); 
			 iotalink_delay_100ns();	
		 }
		 else
		 {
			  SDA_H;
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();			  
			  SDA_L; 
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();
			  iotalink_delay_100ns();
			  iotalink_delay_100ns(); 
		 }	
	 }
 }
//#include "scm_irq.h"


//发送测试
void rgb_send_test (void)
{ 
	 int flags;
	{	
	 rgb_send_package(0xFF,0x00,0x00);
	 rgb_send_package(0xFF,0x00,0x00);
	 rgb_send_package(0xFF,0x00,0x00);
	 rgb_send_package(0xFF,0x00,0x00);
	 rgb_send_package(0xFF,0x00,0x00);
	 rgb_send_package(0xFF,0x00,0x00);
	
	 wlt_ms_delay(500);


		
	 printf("---change----\n");
	
	 rgb_send_package(0x0,0xFF,0x00);
	 rgb_send_package(0x0,0xFF,0x00);
	 rgb_send_package(0x0,0xFF,0x00);
	 rgb_send_package(0x0,0xFF,0x00);
	 rgb_send_package(0x0,0xFF,0x00);
	 rgb_send_package(0x0,0xFF,0x00);
	
	wlt_ms_delay(500);

	}
}




void iotalink_light_driver_init(void)
{

	iotalink_ws2812_gpio_init();
	//pwm
	//wlt_pwm_timer_init();
	//rgb_send_test();
	iotalink_magic_init();

}
//灭整灯
void rgb_colorful_buffer_clean(void)
{
	  unsigned short led = 0;
	  for (led = 0; led < RGB_LED_NUM; led++)
	  {
		  rgb_colorful_values[led][0] = 0;
		  rgb_colorful_values[led][1] = 0;
		  rgb_colorful_values[led][2] = 0;
	  }
}


void  singleColor(unsigned short sh,unsigned char ss,unsigned char sv)
{
	unsigned short led = 0;
	 unsigned char r, g, b;
	 hsv_to_rgb(&r, &g, &b, sh, ss, sv);
	for (led = 0; led < RGB_LED_NUM; led++)
	{
		rgb_colorful_values[led][0] = r;
		rgb_colorful_values[led][1] = g;
		rgb_colorful_values[led][2] = b;
	}


}
void  rgbsingleColor(unsigned char r,unsigned short g,unsigned char b)
{
	unsigned short led = 0;
	for (led = 0; led < RGB_LED_NUM; led++)
	{
		rgb_colorful_values[led][0] = r;
		rgb_colorful_values[led][1] = g;
		rgb_colorful_values[led][2] = b;
	}


}

 //设置第 Num 个灯珠
 void rgb_colorful_buffer_set(unsigned char NUM ,color_t R, color_t G, color_t B )
{
	rgb_colorful_values[NUM][0] = R;
	rgb_colorful_values[NUM][1] = G;
	rgb_colorful_values[NUM][2] = B; 
}

 
  //设置第 Num 个灯珠
 void rgb_magic_rgb_relax_set(unsigned char NUM ,color_t R, color_t G, color_t B )
 {
	  magic_rgb_relax[NUM].r= R;
	  magic_rgb_relax[NUM].g=  G;
	  magic_rgb_relax[NUM].b = B; 
 }

 void  index_hsv_Move_Back (u8 x ,u8 y ,u16 sx,u8 sy ,u8 sz)
 {
 
	 unsigned char j;
	 for (j = y-1; j>x ; j--)
	 {			 
		 sh[j]=sh[j-1];
		 ss[j]=ss[j-1];
		 sv[j]=sv[j-1];
	 }
	 sh[x]=sx;
	 ss[x]=sy;
	 sv[x]=sz;
 }

 void  index_hsv_Move_Pre (u8 x ,u8 y ,u16 sx,u8 sy ,u8 sz)
 {

	 int  j;
	 
	 for (j = x; j< y-1; j++)
	 {			 
		 sh[j] =sh[j+1] ;
		 ss[j] =ss[j+1] ;
		 sv[j] =sv[j+1] ;
	 }
	 sh[y-1]=sx;
	 ss[y-1]=sy;
	 sv[y-1]=sz;


 }

  void  Move_Mun_Pre (int num)
{
	int RGB_LED_NUM= num;

	unsigned char temp[3]={0};
	unsigned char j;
	temp[0]=rgb_colorful_values[0][0];
	temp[1]=rgb_colorful_values[0][1];
	temp[2]=rgb_colorful_values[0][2];
	
	for (j = 0; j<RGB_LED_NUM-1 ; j++)
		{
			
			rgb_colorful_values[j][0] =rgb_colorful_values[j+1][0] ;
			rgb_colorful_values[j][1] =rgb_colorful_values[j+1][1] ;
			rgb_colorful_values[j][2] =rgb_colorful_values[j+1][2] ;
		}
	rgb_colorful_values[RGB_LED_NUM-1][0]=temp[0];
	rgb_colorful_values[RGB_LED_NUM-1][1]=temp[1];
	rgb_colorful_values[RGB_LED_NUM-1][2]=temp[2];
}
  void  Move_Mun_Back  (int num)
{
	int RGB_LED_NUM= num;
	
	unsigned char temp[3]={0};
	unsigned char j;
	temp[0]=rgb_colorful_values[RGB_LED_NUM-1][0];
	temp[1]=rgb_colorful_values[RGB_LED_NUM-1][1];
	temp[2]=rgb_colorful_values[RGB_LED_NUM-1][2];
	
	for (j = RGB_LED_NUM-1; j>0 ; j--)
	{
		
		rgb_colorful_values[j][0] =rgb_colorful_values[j-1][0] ;
		rgb_colorful_values[j][1] =rgb_colorful_values[j-1][1] ;
		rgb_colorful_values[j][2] =rgb_colorful_values[j-1][2] ;
	}
	rgb_colorful_values[0][0]=temp[0];
	rgb_colorful_values[0][1]=temp[1];
	rgb_colorful_values[0][2]=temp[2];
}
 void  Move_Pre ()
 {

	unsigned char temp[3]={0};
	unsigned char j;
	temp[0]=rgb_colorful_values[0][0];
	temp[1]=rgb_colorful_values[0][1];
	temp[2]=rgb_colorful_values[0][2];
	
	for (j = 0; j<RGB_LED_NUM-1 ; j++)
		{
			
			rgb_colorful_values[j][0] =rgb_colorful_values[j+1][0] ;
			rgb_colorful_values[j][1] =rgb_colorful_values[j+1][1] ;
			rgb_colorful_values[j][2] =rgb_colorful_values[j+1][2] ;
		}
	rgb_colorful_values[RGB_LED_NUM-1][0]=temp[0];
	rgb_colorful_values[RGB_LED_NUM-1][1]=temp[1];
	rgb_colorful_values[RGB_LED_NUM-1][2]=temp[2];
}
//数组逐次循环后移
void  Move_Back (void)
{
// //	int RGB_LED_NUM= RGB_LED_NUM_INCREASE;
	
// 	unsigned char temp[3]={0};
// 	unsigned char j;
// 	temp[0]=rgb_colorful_values[RGB_LED_NUM-1][0];
// 	temp[1]=rgb_colorful_values[RGB_LED_NUM-1][1];
// 	temp[2]=rgb_colorful_values[RGB_LED_NUM-1][2];
	
// 	for (j = RGB_LED_NUM-1; j>0 ; j--)
// 	{
		
// 		rgb_colorful_values[j][0] =rgb_colorful_values[j-1][0] ;
// 		rgb_colorful_values[j][1] =rgb_colorful_values[j-1][1] ;
// 		rgb_colorful_values[j][2] =rgb_colorful_values[j-1][2] ;
// 	}
// 	rgb_colorful_values[0][0]=temp[0];
// 	rgb_colorful_values[0][1]=temp[1];
// 	rgb_colorful_values[0][2]=temp[2];

	unsigned char temp[3]={0};
	unsigned char j;
	temp[0]=rgb_colorful_values[RGB_LED_NUM-1][0];
	temp[1]=rgb_colorful_values[RGB_LED_NUM-1][1];
	temp[2]=rgb_colorful_values[RGB_LED_NUM-1][2];
	for (j = RGB_LED_NUM-1; j>0 ; j--)
	{
		rgb_colorful_values[j][0] =rgb_colorful_values[j-1][0] ;
		rgb_colorful_values[j][1] =rgb_colorful_values[j-1][1] ;
		rgb_colorful_values[j][2] =rgb_colorful_values[j-1][2] ;
	}
	rgb_colorful_values[0][0]=temp[0];
	rgb_colorful_values[0][1]=temp[1];
	rgb_colorful_values[0][2]=temp[2];
}

 //在  下标x后 插入某值rgb    ，其他值后移
void  index_colorful_buffer_Move_Back (u8 x ,u8 y ,u8 r,u8 g ,u8 b)
{

	unsigned char j;

	for (j = y-1; j>x ; j--)
	{			
		rgb_colorful_values[j][0]=rgb_colorful_values[j-1][0];
		rgb_colorful_values[j][1]=rgb_colorful_values[j-1][1];
		rgb_colorful_values[j][2]=rgb_colorful_values[j-1][2];
	}
	rgb_colorful_values[x][0]=r;
	rgb_colorful_values[x][1]=g;
	rgb_colorful_values[x][2]=b;
}

void  index_colorful_buffer_Move_Pre (u8 x ,u8 y ,u8 r,u8 g ,u8 b)
{

	unsigned char j;
	
	for (j = x; j< y-1; j++)
	{			
		rgb_colorful_values[j][0]=rgb_colorful_values[j+1][0];
		rgb_colorful_values[j][1]=rgb_colorful_values[j+1][1];
		rgb_colorful_values[j][2]=rgb_colorful_values[j+1][2];

	}
	rgb_colorful_values[y-1][0]=r;
	rgb_colorful_values[y-1][1]=g;
	rgb_colorful_values[y-1][2]=b;

}
//在  下标x后 插入某值sx，其他值后移
void  index_rgb_Move_Back (u8 x ,u8 y ,u8 sx,u8 sy ,u8 sz)
{

	unsigned char j;
	for (j = y-1; j>x ; j--)
	{			
		sr[j]=sr[j-1];
		sg[j]=sg[j-1];
		sb[j]=sb[j-1];
	}
	sr[x]=sx;
	sg[x]=sy;
	sb[x]=sz;
}

void  index_rgb_Move_Pre (u8 x ,u8 y ,u8 sx,u8 sy ,u8 sz)
{

	unsigned char j;
	
	for (j = x; j< y-1; j++)
	{			
			sr[j] =sr[j+1] ;
			sg[j] =sg[j+1] ;
			sb[j] =sb[j+1] ;
	}
	sr[y-1]=sx;
	sg[y-1]=sy;
	sb[y-1]=sz;
}

//数组逐次循环前移
void  Array_Color_Move_Pre (u8 x ,u8 y,u8* array)
{
	unsigned char temp=0;
	unsigned char j;
	temp=*(array+x);
	for (j = x; j< y-1 ; j++)
	{
		*(array+j)=*(array+j+1);
	}
	*(array+y-1)=temp;;
}


//数组逐次循环后移
void  Array_Color_Move_Back (u8 x ,u8 y,u8 * array)
{
	unsigned char temp=0;
	unsigned char j;
	temp=*(array+y-1) ;
	for (j = y-1; j>x ; j--)
	{
			
		*(array+j) =*(array+j-1) ;			
	}
	*(array+x)=temp;
}
//跳变RGG 数据输出 
 void iotalink_write_rgb_buffer(void )
 {
	u8 i=0;
	 for (i = 0; i<RGB_LED_NUM ; i++)
	 {			
		 rgb_colorful_buffer_set(i ,sr[i], sg[i], sb[i]); //写入当前点rgb	  
	 }	
	 rgb_value_sync(); //输出数据	
}
 void rgb_buffer_clean(void)
  {
	   unsigned short led = 0;
	   for (led = 0; led < RGB_LED_NUM; led++)
	   {
		   sr[led]=0;
		   sg[led]=0;
		   sb[led]=0;
	   }
  }

 void rgb_bk_buffer_clean(void)
 {
	  unsigned short led = 0;
	  for (led = 0; led < RGB_LED_NUM; led++)
	  {
		  sr_bk[led] =0;
		  sg_bk[led]=0;
	      sb_bk[led] = 0;
	  }
 }
 void iotalink_write_rgb_bk_buffer(void )
 {
	u8 i=0;
	 for (i = 0; i<RGB_LED_NUM ; i++)
	 {			
		 rgb_colorful_buffer_set(i ,sr_bk[i], sg_bk[i], sb_bk[i]); //写入当前点rgb	    
	 }	
	 rgb_value_sync(); //输出数据	
 }

 
int wlt_light_tool_get_abs_value( int value)
{
    return (value > 0 ? value : -value);
}


//呼吸调用
void  iotalink_hsv_breath(void)
{
	unsigned int i = 0 ;
   u8  sv_temp=0; 
   static u8 magicunit_bak=0;
   while(sv[0]!=sv_temp)//渐渐变亮
   {   
   
		for (i = 0; i<RGB_LED_NUM ; i++)   
		{
			if(sg_light_ctrl_data.mode == CUSTOME_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.custome_unit; 
					 return ;
				}
			}
			else if(sg_light_ctrl_data.mode == SCENE_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.magicunit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.magicunit; 
					return ;
				}
			}
			else return;

			hsv_to_rgb(&r, &g, &b, sh[i], ss[i], sv_temp);		
			rgb_colorful_buffer_set(i , r,	g, b ); 		
		}
		rgb_value_sync(); 
		sv_temp++;
		if (sv<20&&sv>10)wlt_ms_delay(3);//非线性加点延时更平滑,高了会有闪烁感
		if (sv<=10)wlt_ms_delay(5); 
		wlt_ms_delay(magic_rate);		//延时调速+-+-------
   }
   while(0!=sv_temp)//渐渐变暗
   {
		for (i = 0; i<RGB_LED_NUM ; i++)   
		{
			if(sg_light_ctrl_data.mode == CUSTOME_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.custome_unit; 
					 return ;
				}
			}
			else if(sg_light_ctrl_data.mode == SCENE_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.magicunit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.magicunit; 
					return ;
				}
			}
			hsv_to_rgb(&r, &g, &b, sh[i], ss[i], sv_temp);		
			rgb_colorful_buffer_set(i , r,	g, b ); 			
		}
		rgb_value_sync(); 
		sv_temp--;
		if (sv<20&&sv>10)wlt_ms_delay(3);//非线性加点延时更平滑,高了会有闪烁感
		if (sv<=10)wlt_ms_delay(5);
		wlt_ms_delay(magic_rate);		//延时调速+-+-------   
   }
}

//用于渐变RGB 数据控制	1
static void iotalink_rgb_relax(void)
{
   static s32 diff_red, diff_green, diff_blue;
   static  s32 uiGain ;
   uiGain=2;//(100-magic_rate)/15+1
   static s32 diffRed ,diffGreen,diffBlue;
   u8 i,j,k ;  
   static u8 magicunit_bak = 0;
   
   do//11变化
   {		   
			for (k=0;k<RGB_LED_NUM;k++)
			{
				if(sg_light_ctrl_data.mode == CUSTOME_MODE)
				{
					if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
					{
						 magicunit_bak = sg_light_ctrl_data.custome_unit; 
						 return ;
					}
				}
				else if(sg_light_ctrl_data.mode == SCENE_MODE)
				{
					if (magicunit_bak != sg_light_ctrl_data.magicunit||LOCAL_MAGIC_MODE==0)
					{
						 magicunit_bak = sg_light_ctrl_data.magicunit; 
						return ;
					}
				}
			   else return;


			   //实时rgb 差值
				diff_red   = sr[k] - sr_bk[k];
				diff_green = sg[k] - sg_bk[k];
				diff_blue  = sb[k] - sb_bk[k];				
			   if(diff_red != 0)
			   {
				   
				   if(wlt_light_tool_get_abs_value(diff_red) < uiGain){
						sr_bk[k] += diff_red;
				   }else{
					   if(diff_red < 0){
							sr_bk[k] -= uiGain;
					   }else{
							sr_bk[k] += uiGain;
					   }
				   }
			   }   
			   
			   if(diff_green != 0)
			   {
				   if(wlt_light_tool_get_abs_value(diff_green) < uiGain){
					   sg_bk[k] += diff_green;
				   }else{
					   if(diff_green < 0){
						   sg_bk[k] -= uiGain;
					   }else{
						   sg_bk[k] += uiGain;
					   }
				   }
			   }   
			   if(diff_blue != 0){
				   if(wlt_light_tool_get_abs_value(diff_blue) < uiGain){
						   sb_bk[k] += diff_blue;
				   }else{
					   if(diff_blue < 0){
						   sb_bk[k] -= uiGain;
					   }else{
						   sb_bk[k] += uiGain;
					   }
				   }
			   }
			}
			if(sg_light_ctrl_data.switch_status== 0)
			{
				///rgb_buffer_clean();
				diff_red   = 0;
				diff_green = 0;
				diff_blue  = 0;
			   iotalink_write_rgb_bk_buffer();
				break;//关灯不及时问题
			}
		   wlt_ms_delay(magic_rate+50);
		   iotalink_write_rgb_bk_buffer();					
   }while((diff_green != 0)||(diff_red != 0)||(diff_blue!= 0));
}


//每次过渡输出
 static int  iotalink_rgb_relax_1(u8 step)
{
	 //  u8 step=40;
	   static  s32 gain_red,gain_green,gain_blue ;
	   static s32 diffRed ,diffGreen,diffBlue;
	   u8 i=0,j,k=0 ;  
	   static u8 magicunit_bak = 0;
	   for (i=1;i<step;i++)
	   {
			if(sg_light_ctrl_data.mode == CUSTOME_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.custome_unit; 
					return ;
				}
			}
			else if(sg_light_ctrl_data.mode == SCENE_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.magicunit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.magicunit; 
					return ;
				}
			}
			else return;

			for (k=0;k<RGB_LED_NUM;k++)
			{
				   //实际rgb差值
					diffRed   = sr[k] - sr_bk[k];
					diffGreen = sg[k] - sg_bk[k];
					diffBlue  = sb[k] - sb_bk[k];  
					
					//步长
					gain_red=diffRed/step;
					gain_green=diffGreen/step;
					gain_blue=diffBlue/step; 
					
					//目标数值	
					rgb_colorful_values[k][0]=sr_bk[k]+gain_red*i;					
					rgb_colorful_values[k][1]=sg_bk[k]+gain_green*i;
					rgb_colorful_values[k][2]=sb_bk[k]+gain_blue*i;
					//关灯
					if((LOCAL_MAGIC_MODE==false))
					{
							k=RGB_LED_NUM;
							return ;
					}  
			}//magic_rate/10+20
			wlt_ms_delay(magic_rate*0.2+10);
			rgb_value_sync(); //输出数据
			
	   }   
	   memcpy(sr_bk,sr,sizeof(sr));
	   memcpy(sg_bk,sg,sizeof(sg));
	   memcpy(sb_bk,sb,sizeof(sb));
}



//每次过渡输出 自定义里
 static int  iotalink_rgb_relax_2(u8 step)
{
	 //  u8 step=40;
	   static  s32 gain_red,gain_green,gain_blue ;
	   static s32 diffRed ,diffGreen,diffBlue;
	   u8 i=0,j,k=0 ;  
	   static u8 magicunit_bak = 0;
	   for (i=1;i<step;i++)
	   {
			if(sg_light_ctrl_data.mode == CUSTOME_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.custome_unit; 
					 return ;
				}
			}
			else if(sg_light_ctrl_data.mode == SCENE_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.magicunit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.magicunit; 
					return ;
				}
			}
			for (k=0;k<RGB_LED_NUM;k++)
			{
				   //实际rgb差值
					diffRed   = sr[k] - sr_bk[k];
					diffGreen = sg[k] - sg_bk[k];
					diffBlue  = sb[k] - sb_bk[k];  
					
					//步长
					gain_red=diffRed/step;
					gain_green=diffGreen/step;
					gain_blue=diffBlue/step; 
					
					//目标数值	
					rgb_colorful_values[k][0]=sr_bk[k]+gain_red*i;					
					rgb_colorful_values[k][1]=sg_bk[k]+gain_green*i;
					rgb_colorful_values[k][2]=sb_bk[k]+gain_blue*i;
					//关灯
					if((LOCAL_MAGIC_MODE==false))
					{
							k=RGB_LED_NUM;
							return ;
					}  
			}//magic_rate/10+20
			wlt_ms_delay(20/(102-magic_rate)+10);
			rgb_value_sync(); //输出数据
			
	   }   
	   memcpy(sr_bk,sr,sizeof(sr));
	   memcpy(sg_bk,sg,sizeof(sg));
	   memcpy(sb_bk,sb,sizeof(sb));
}

//颜色分段
/*
 hsv_h_t s     			颜色设置
 unsigned char * sh		颜色输出到sh[]
unsigned char x 		灯珠段起点
unsigned char y   		灯珠段终点
*/
void  Color_Section( unsigned char x,unsigned char y, hsv_h_t s,unsigned char * sh)
{
	 unsigned int i = 0 ;
	  unsigned char r, g, b;  
	  		sh+=x;//指针偏移
	 for (i = x; i<y ; i++)
		{			
		  *sh=s;
		   sh++;					 
		}					
}



//解析字符串 构建颜色组
/*
num :颜色组
step:过渡分级
*/
void iotalink_color_transition(u8 num, u8 step , u8 *pSceneData,   MAGIC_SCENE_DATA_T  *pCtrlParam)
{
	 u16 usBrightness = 0, usTempature = 0;
	 u16 usValH = 0, usValS = 0, usValV = 0, usValT;
	 u16 usValR = 0, usValG = 0, usValB = 0;
	 mode_i =2;//第3个颜色
	 mode_k =RGB_LED_NUM;
	 
	 color_rgb_t RGBValue;
	 u16 i =0,k;
	 
	 static  s32 uiGain_red  ,uiGain_green,uiGain_blue ;
	 
	 static s32 diffRed ,diffGreen,diffBlue;	  
	 pCtrlParam->magicallcnt =num*step;//增加后的颜色分组	
	 
	 usValV=pSceneData[3];
	 
	 usValV = usValV == 0 ? 1: usValV; //这个面板1%会下发 0 
	 
//	 if(MUSIC_LOCAL_MODE)usValV =100;
	for (i=0; i<num;i++)
	{
		usValH = pSceneData[5 + 4*i]*255+pSceneData[6 + 4*i];
		usValS = pSceneData[7 + 4*i];
		usValT = pSceneData[8 + 4*i];		

//		usValV =usValT;

//		usValV = usValV == 0 ? 100: usValV;
	
	

		pCtrlParam->magic_hsv[i].sh = usValH;
		pCtrlParam->magic_hsv[i].ss =  usValS;
		pCtrlParam->magic_hsv[i].sv = usValV ;	
		hsv_to_rgb(&usValR, &usValG, &usValB,usValH, usValS, usValV);//解析幻彩rgb(0-255)
		pCtrlParam->magic_rgb[i].r = usValR;
		pCtrlParam->magic_rgb[i].g =  usValG;
		pCtrlParam->magic_rgb[i].b= usValB; 				
		//printf("1======[%d] h:%d s:%d v:%d ======\n",i,pCtrlParam->magic_hsv[i].sh,pCtrlParam->magic_hsv[i].ss ,pCtrlParam->magic_hsv[i].sv );
		printf("1======[%d] r:%d g:%d b:%d ======\n",i,pCtrlParam->magic_rgb[i].r,pCtrlParam->magic_rgb[i].g ,pCtrlParam->magic_rgb[i].b );
	}	
	//场景2 不需要过渡
		if(sg_light_ctrl_data.mode ==CUSTOME_MODE) iotalink_234_mode_mode_init();
//		if(MAGIC_SCENE_DATA.magicunit==12)
		if(pSceneData[0]==0)		
		{
			pCtrlParam->magicallcnt =num;//增加后的颜色分组	
			 return ;
		}
		pCtrlParam->magic_rgb[num].r=pCtrlParam->magic_rgb[0].r;
		pCtrlParam->magic_rgb[num].g=pCtrlParam->magic_rgb[0].g;
		pCtrlParam->magic_rgb[num].b=pCtrlParam->magic_rgb[0].b;
		for (i= 0; i<num; i++)
		{	
				//实际rgb 差值
				 diffRed   = pCtrlParam->magic_rgb[i+1].r - pCtrlParam->magic_rgb[i].r;
				 diffGreen = pCtrlParam->magic_rgb[i+1].g - pCtrlParam->magic_rgb[i].g;
				 diffBlue  = pCtrlParam->magic_rgb[i+1].b - pCtrlParam->magic_rgb[i].b;
				 //实时差值
  		     	uiGain_red	 = diffRed/step;
				uiGain_green = diffGreen/step;
				uiGain_blue  = diffBlue/step;
				for (k=0;k<step;k++)//固定step个数据        60/15
				{	
					magic_rgb_relax[i*step+k].r =pCtrlParam->magic_rgb[i].r+uiGain_red*k;
					magic_rgb_relax[i*step+k].g = pCtrlParam->magic_rgb[i].g+uiGain_green*k;
					magic_rgb_relax[i*step+k].b = pCtrlParam->magic_rgb[i].b+uiGain_blue*k;						
				}		
		}
		for (i= 0; i<pCtrlParam->magicallcnt; i++)
		{
			pCtrlParam->magic_rgb[i].r=magic_rgb_relax[i].r;
			pCtrlParam->magic_rgb[i].g=magic_rgb_relax[i].g;
			pCtrlParam->magic_rgb[i].b=magic_rgb_relax[i].b; 	
			printf("2======[%d] r:%d g:%d b:%d ======\n",i,pCtrlParam->magic_rgb[i].r,pCtrlParam->magic_rgb[i].g ,pCtrlParam->magic_rgb[i].b );
		}
}

/*公版静态模式 :
*
*	i:	app可自定义15组自定义颜色
*	j:loop : 每个颜色连续占的灯珠数(（过渡色在解析里加）)
*/
void  iotalink_magic_scene_static(void)
{
	// 原: loop=(RGB_LED_NUM+5)/MAGIC_SCENE_DATA.magicallcnt+1,
	// 改：loop=RGB_LED_NUM/MAGIC_SCENE_DATA.magicallcnt
	
   unsigned char i=0,j=0 ,loop=(RGB_LED_NUM)/(MAGIC_SCENE_DATA.magicallcnt),num=0, num_tep=0; 

	for (i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
	{
	   for (j= 0; j<loop;j++)
	   {		   
			rgb_colorful_buffer_set(num,MAGIC_SCENE_DATA.magic_rgb[i].r,MAGIC_SCENE_DATA.magic_rgb[i].g,MAGIC_SCENE_DATA.magic_rgb[i].b);  
			num++;//灯珠点
		   // if (num>=RGB_LED_NUM)break;
	   }
	   //if (num>=RGB_LED_NUM)break;
	}
	num_tep=num;
	for (i= num; i<RGB_LED_NUM_INCREASE; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
	{
		rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i-num_tep].r,MAGIC_SCENE_DATA.magic_rgb[i-num_tep].g,MAGIC_SCENE_DATA.magic_rgb[i-num_tep].b);    
	}	   
	rgb_value_sync();//输出
}

/***************************************************************************************/

//整灯同步呼吸测试
void  colorful_test4(void)
{
	unsigned int i = 0 ;
	static bool flag = 0;
	static hsv_h_t sh = 340;
	static hsv_s_t ss = 100;
	static hsv_v_t sv = 100;
	unsigned char r, g, b;
	if (flag == 0)
	{
		for (i = 0; i<RGB_LED_NUM ; i++)
		{
			hsv_to_rgb(&r, &g, &b, sh, ss, sv);		 	
			rgb_colorful_buffer_set(i , r,  g, b );	
		}
		rgb_value_sync(); 
		sv += 1;
	    if (sv > 80)//亮度80开始减弱
	    {
	       flag = 1;
	    }
		if (sv<20&&sv>10)wlt_ms_delay(3);//非线性加点延时更平滑,高了会有闪烁感
		if (sv<=10)wlt_ms_delay(5);
	}
	if (flag == 1)
	{
		 for (i = 0; i<RGB_LED_NUM ; i++)
		 {
			hsv_to_rgb(&r, &g, &b, sh, ss, sv);		 	
			rgb_colorful_buffer_set(i , r,  g, b );	
		 }
		 rgb_value_sync(); 
		sv -= 1;
	    if (sv < 2)//亮度1开始增强
	    {
	       flag = 0;
	    }
		if (sv<20&&sv>10)wlt_ms_delay(3);
		if (sv<=20)wlt_ms_delay(5);
	}
	//暖色
	if (sv == 2 )
		{
			sh+=5;
			if(sh>360)sh=340;
		}		
	wlt_ms_delay(4*default_magic_rate);			//延时调速+-+-------
}

//分 N==2  段 叠 加(掉落累加)
/*
j；  分段 RGB_LED_NUM/N
interval :  间隔   RGB_LED_NUM/N

*/
void colorful_test2_2(void)
{
	unsigned int i = 0,j=0;
	static hsv_h_t sh1 = 100;
	static  hsv_s_t ss = 100;
	static  hsv_v_t sv = 100;
	static  unsigned char num =1; //默认分2段RGB_LED_NUM/2
	u8 interval =RGB_LED_NUM/2;//奇数
	 unsigned char r, g, b;
	 hsv_to_rgb(&r, &g, &b, sh1, ss, sv);
		for (i =0 ; i<num; i++)
		{	
			//if (LOCAL_MAGIC_MODE!=true)return ;
			for (j=0;j<2;j++)//分2段
			{	
				rgb_colorful_buffer_set(i+interval*j , r,  g, b );//前一位置亮10=RGB_LED_NUM/5
				
			}				
			rgb_value_sync();
			wlt_ms_delay(default_magic_rate);
			if (LOCAL_MAGIC_MODE!=true){printf ("colorful_test2_2:\n"); return ;}
			if (i<num)
			{	
				for (j=0;j<2;j++)//分2段	
				{	
					rgb_colorful_buffer_set(i+interval*j , 0,  0, 0 );//前一位置灭
					
				}
			}			
			rgb_value_sync();		
			wlt_ms_delay(default_magic_rate); 		
		}
		num--;//叠加递减
		if (num==0)//一轮结束 颜色切换
		{
			num = interval+RGB_LED_NUM%2;
			sh1+=60;
			if(sh1>=360)sh1=0;
			printf ("6sh1:%d\n",sh1);
			rgb_colorful_buffer_clean();	
		}
		for (j=0;j<2;j++)//分2段	
		{	
			rgb_colorful_buffer_set(num+interval*j , r,  g, b );//保持最后位置亮  num= 	 9 8 7 ....
		} 			
		wlt_ms_delay(default_magic_rate);
		
}


//跑马灯初始化
void  colorful_paoma_init( void  )
{
	 unsigned int i = 0;
	 unsigned char r, g, b;
	/* static hsv_v_t sv[] = {0,  0,  3  ,10 ,30, 50, 65, 80 , 
							100,80,65, 50 ,30, 10  ,  5,   0,
							0,  3  ,10 ,30, 50, 65, 80 , 100 ,
							80,65, 50 ,40 ,30, 10    ,7,   5,      0,
							0,  5  ,10 ,30,40, 50, 65, 80 ,      100,
							80,65, 50 ,30, 10    ,7,  5,  3,						
					};//亮度变化模式2(呼吸)*/
	static hsv_h_t sh = 0;
	static hsv_s_t ss = 100;
	static hsv_v_t sv = 100;
					
	  rgb_colorful_buffer_clean();
	  
	  //初始状态
	 for (i = 0; i<RGB_LED_NUM ; i++)	 	
	 {
		  if ((i%3)==0) {  rgb_colorful_buffer_set(i , 0,  0, 0 );}
		  if ((i<3&&i>0)||(i<12&&i>9)||(i<21&&i>18)||(i<30&&i>27)||(i<39&&i>36)||(i<48&&i>45))  	{ hsv_to_rgb(&r, &g, &b, 240, ss, sv);rgb_colorful_buffer_set(i , r,  g, b );}			  
		  if ((i<6&&i>3)||(i<15&&i>12)||(i<24&&i>21)||(i<33&&i>30)||(i<42&&i>39)) { hsv_to_rgb(&r, &g, &b, 120, ss, sv);rgb_colorful_buffer_set(i , r,  g, b );}
		  if ((i<9&&i>6)||(i<18&&i>15)||(i<27&&i>24)||(i<36&&i>33)||(i<45&&i>42)||i==49||i==0){hsv_to_rgb(&r, &g, &b, 0, ss, sv);rgb_colorful_buffer_set(i , r,  g, b );}
			  
	 }
	 rgb_value_sync(); 
	
}


void  iotalink_mode_caihong_init( void  )
{
	  unsigned int i ;
       hue=0;  	  
	  for(i = 0 ; i<RGB_LED_NUM ; i++)
	  {					 		  
		  hsv_to_rgb(&r, &g, &b, hue, 100, MAGIC_SCENE_DATA.magic_hsv[0].sv);//亮度可调
		  index_rgb_Move_Pre(0,RGB_LED_NUM, r,g,b);//写入sr sbsg

		  rgb_magic_rgb_relax_set(i, r,g,b);
		  hue+=3;		 		 	 
	  }	
	  iotalink_write_rgb_buffer();//初始化输出
 
}


void  iotalink_mode_caihong_sync( void  )
{
  if(hue>=360 ) hue=0 ; 

  hsv_to_rgb(&r, &g, &b, hue, 100, MAGIC_SCENE_DATA.magic_hsv[0].sv);//用全局的那个sh
  index_rgb_Move_Pre(0,RGB_LED_NUM, r,g, b);
  iotalink_write_rgb_buffer();//初始化输出  
  hue+=3;
 	

}

  
//幻彩变化方式	
typedef enum
{
		MAGIC_SCENE_STATIC =0,//静态	   
		MAGIC_SCENE_RELAX ,//淡入淡出
		MAGIC_SCENE_JUMP,//跳变
		MAGIC_SCENE_BREATHE,//呼吸
		MAGIC_SCENE_TWINKLE,//闪烁
		MAGIC_SCENE_WATER=10,
		MAGIC_SCENE_RAINBOW,
		MAGIC_SCENE_MAX,
}MAGIC_CHANGE_MODE_E;


//全段 或整段 
void  iotalink_magic_scene_relax(int segment ,int    local_change_mode)
{

	unsigned char i,j ,led, num;  

	static u8 magicunit_bak = 0;

	 num=RGB_LED_NUM/segment;//默认分段分成5段
	   // num = RGB_LED_NUM ; //全段

   for (i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组
   {
	   
	
	   for (j= 0; j<num ; j++)//分5区，40/2/5 == 每组4个
	   {
			if(sg_light_ctrl_data.mode == CUSTOME_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.custome_unit; 
					 return ;
				}
			}
			else if(sg_light_ctrl_data.mode == SCENE_MODE)
			{
				if (magicunit_bak != sg_light_ctrl_data.magicunit||LOCAL_MAGIC_MODE==0)
				{
					 magicunit_bak = sg_light_ctrl_data.magicunit; 
					return ;
				}
			}
	
		   switch(local_change_mode)
		   {
			   case MAGIC_SCENE_RELAX://协同颜色亮度渐变	   
				   index_rgb_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[i].r,MAGIC_SCENE_DATA.magic_rgb[i].g,MAGIC_SCENE_DATA.magic_rgb[i].b);
				   break;
			   case MAGIC_SCENE_JUMP://跳变
			   
				   index_rgb_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[i].r, MAGIC_SCENE_DATA.magic_rgb[i].g, MAGIC_SCENE_DATA.magic_rgb[i].b);
				   break;
			   case MAGIC_SCENE_TWINKLE://闪烁
			   case MAGIC_SCENE_BREATHE://呼吸
				   index_hsv_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_hsv[i].sh, MAGIC_SCENE_DATA.magic_hsv[i].ss, MAGIC_SCENE_DATA.magic_hsv[i].sv);
				   break;
			   
		   }
	   }
	//   if (magic_init_en)
	   {
		   switch(local_change_mode)
		   {
			   case MAGIC_SCENE_RELAX://协同颜色亮度渐变			   
				   iotalink_rgb_relax();
				   break;		   
			   case MAGIC_SCENE_JUMP://跳变
				   iotalink_write_rgb_buffer();
				   //iotalink_write_hsv_buffer();
				   wlt_ms_delay(magic_rate*25);
				   break;
				   
			   case MAGIC_SCENE_BREATHE:
				   iotalink_hsv_breath();
				   
				   break;
			   case MAGIC_SCENE_TWINKLE://闪烁(跳变中间加灭灯)
				   iotalink_write_hsv_buffer();
				   wlt_ms_delay(magic_rate*18);
				   singleColor(0, 0, 0);
				   rgb_value_sync();
				   wlt_ms_delay(magic_rate*18);
				   break;
			   default:
				   break;
		   }
	   }
   
   }													   

}



//---------------------好易达场景 先放到200 +场景下标里测试 -------------------------------------/

//场景1：日出
void wlt_mode_sunup(void)
{
	static uint16_t step_bright = 0;
	static uint16_t step_color = 0;

	uint32_t total = 80;

	// 检查是否是新下发的指令
	if (scene_reset_flag) {
		step_bright = 0;
		step_color = 0;
		scene_reset_flag = false;
	}

	if(step_bright <= 255)
	{
		uint8_t r = (uint8_t)((uint32_t)255 * step_bright / 255);
		uint8_t g = (uint8_t)((uint32_t)51 * step_bright / 255);
		uint8_t b = (uint8_t)((uint32_t)0 * step_bright / 255);

		for(uint8_t i = 0; i < RGB_LED_NUM; i++)
		{
			rgb_colorful_buffer_set(i, r, g, b);
		}

		step_bright++;
	}else{
		if(step_color <= total)
		{
			uint8_t r = (uint8_t)( 255*(total-step_color)/total + 255*step_color/total );
			uint8_t g = (uint8_t)( 51*(total-step_color)/total + 255*step_color/total );
			uint8_t b = (uint8_t)( 0*(total-step_color)/total + 255*step_color/total );

			for(uint8_t i = 0; i < RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i, r, g, b);
			}

			step_color++;
		}
	}

	rgb_value_sync();
	wlt_ms_delay(magic_rate/5+10);

}

//场景2：日落
void wlt_mode_sundown(void)
{
	static uint16_t step_color = 0;
	static uint16_t step_bright = 0;

	uint32_t total = 80;
	const uint8_t r_min = 50;  //红光下限50，不再继续降低

	// 检查是否是新下发的指令
	if (scene_reset_flag) {
		step_color = 0;
		step_bright = 0;
		scene_reset_flag = false;
	}

	uint8_t r,g,b;

	if(step_color <= total)
	{
		// 第一阶段：白光(255,255,255) 过渡到最大亮度橙色(255,51,0)
		r = (uint8_t)( 255*(total-step_color)/total + 255*step_color/total );
		g = (uint8_t)( 255*(total-step_color)/total + 51*step_color/total );
		b = (uint8_t)( 255*(total-step_color)/total +  0*step_color/total );

		for(uint8_t i = 0; i < RGB_LED_NUM; i++)
		{
			rgb_colorful_buffer_set(i, r, g, b);
		}

		step_color++;
	}else{
		//第二阶段：橙色从最亮逐步变暗，红光最低限制到 r_min=50
		if(step_bright <= 255)
		{
			uint8_t r = (uint8_t)((uint32_t)255 * (255-step_bright) / 255);
			if(r < r_min)
			{
				r = r_min;
			}
			g = (uint8_t)((uint32_t)r * 51U / 255U);
			b = 0;

			for(uint8_t i = 0; i < RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i, r, g, b);
			}

			step_bright++;
		}

	}

	rgb_value_sync();
	wlt_ms_delay(magic_rate/5+10);
}


//场景3：生日
void wlt_birthday(void)
{
	const uint8_t BLOCK_LEN    = 5;
    const uint8_t MIN_BLOCK    = 3;
    const uint8_t MAX_BLOCK    = 5;

	//全部熄灭缓存
	for(uint8_t i = 0; i < RGB_LED_NUM; i++)
	{
		rgb_colorful_buffer_set(i, 0, 0, 0);
	}

	uint8_t block_cnt = (rand() % (MAX_BLOCK - MIN_BLOCK + 1)) + MIN_BLOCK;

	for(uint8_t n = 0; n < block_cnt; n++)
	{
		// H：0~359，S=100，V=100
		uint16_t h360 = rand() % 360;
		uint8_t s = 100;
		uint8_t v = 100;

		uint8_t r,g,b;
		//调用你提供接口
		hsv_to_rgb(&r, &g, &b, h360, s, v);

		uint8_t pos_max = RGB_LED_NUM - BLOCK_LEN;
		uint8_t pos = rand() % (pos_max + 1);

		rgb_colorful_buffer_set(pos,     r, g, b);
		rgb_colorful_buffer_set(pos + 1, r, g, b);
		rgb_colorful_buffer_set(pos + 2, r, g, b);
		rgb_colorful_buffer_set(pos + 3, r, g, b);
		rgb_colorful_buffer_set(pos + 4, r, g, b);
	}

	rgb_value_sync();

	wlt_ms_delay(magic_rate / 5 + 40);
}


//场景4：烛光
void wlt_candlelight(void)
{
	static uint16_t step_bright = 0;
	static uint8_t progress = 0;

	if(0 == progress)
	{
		if(255 == step_bright)
		{
			progress = 1;
		}

		uint8_t r = (uint8_t)((uint32_t)255 * step_bright / 255);
		uint8_t g = (uint8_t)((uint32_t)51 * step_bright / 255);
		uint8_t b = (uint8_t)((uint32_t)0 * step_bright / 255);

		for(uint8_t i = 0; i < RGB_LED_NUM; i++)
		{
			rgb_colorful_buffer_set(i, r, g, b);
		}
		if(step_bright < 255)
			step_bright += 5;
	}else{

		if(0 == step_bright)
		{
			progress = 0;
		}
		
		uint8_t r = (uint8_t)((uint32_t)255 * step_bright / 255);
		uint8_t g = (uint8_t)((uint32_t)51 * step_bright / 255);
		uint8_t b = (uint8_t)((uint32_t)0 * step_bright / 255);

		for(uint8_t i = 0; i < RGB_LED_NUM; i++)
		{
			rgb_colorful_buffer_set(i, r, g, b);
		}

		if(step_bright > 0)
			step_bright -= 5;
	}

	rgb_value_sync();
	wlt_ms_delay(magic_rate/20+1);
   
}


//场景5： 烟花
void  colorful_firework(void)
{

	int RGB_LED_NUM=36;
	
	unsigned char i ,j,loop;  

     hsv_s_t ss = 100;	
	 hsv_v_t sv =100;
	 static char  num[30]={  0,1,5,6,7,8,
							 9,11,12,14,16,18,
							 19,20,21,22,25,22,
							 27,28,29,31,32,33,
						 35,36,37,40,42,44,
					 };

	 hsv_s_t sh1= 0;
	 	hsv_s_t sh2[30]={0,    25,   50,  0,   100,
					125,  150, 175, 200 , 225, 
					250 , 275, 300, 325,   350,
					240,  100,   155,   0,  75,
					125,  150, 175, 200 , 225,
						240,  100,   155,   0,  75,
					};

//烟花发射-----》《-----
	 singleColor(0, 0, 0);//清空  
	 rgb_value_sync();	
	// bk_printf("==========num:%d=\n",RGB_LED_NUM);
	for (i = 0; i<RGB_LED_NUM ; i++)
	{
	if (LOCAL_MAGIC_MODE==0||sg_light_ctrl_data.magicunit!=5)return;
	   	sh1+=10;
		if (i>=RGB_LED_NUM/2) sv =0;//后半段0
		hsv_to_rgb(&r, &g, &b, sh1, ss, sv);	//转化
		index_colorful_buffer_Move_Pre(RGB_LED_NUM/2,RGB_LED_NUM, r,g, b );
		index_colorful_buffer_Move_Back(0,RGB_LED_NUM/2, r,	g, b );
		rgb_value_sync();
		wlt_ms_delay(default_magic_rate*10);
	}
//爆炸    @#@#@**@**#**@#*@#**#@
//随机亮点及颜色DISCO

	for (loop = 0; loop<15; loop++)
	{
		for (i =0 ; i <sizeof(num); i++)
		{
			if (LOCAL_MAGIC_MODE==0||sg_light_ctrl_data.magicunit!=5)return;

			hsv_to_rgb(&r, &g, &b,sh2[i],100, 100);	//转化	sh[i]	
			rgb_colorful_buffer_set(num[i], r,	g, b ); //写入当前点rgb	
			//下一次随机亮点及颜色			
			num[i] = rand()%RGB_LED_NUM;
			sh2[i] = rand()%360; 		
	  	}
		 rgb_value_sync();//闪一次
	 	 wlt_ms_delay(default_magic_rate*20);
		 singleColor(0, 0, 0);//清空		
	}
	
}

//========================================

#define BLOCK_COUNT         5
#define BLOCK_LEN           6
#define MOVE_STEP           1

typedef struct
{
    int16_t y;             //色块起始y坐标
    int16_t hue;
	uint8_t active;
    uint8_t dir;           // 1向上；0向下
    uint8_t loop_cnt;      //往复循环计数
}MoveBlock_t;

static MoveBlock_t blk[BLOCK_COUNT];


//场景6：聚会
void  wlt_juhui(void)
{
	if(scene_reset_flag)
    {
        for(uint8_t i = 0; i < BLOCK_COUNT; i++)
        {
            blk[i].active = 1;
            blk[i].y = rand() % (RGB_LED_NUM - BLOCK_LEN);
            blk[i].hue = rand() % 360;
            blk[i].dir = 1;      //初始向上移动
            blk[i].loop_cnt = 0;
        }
        scene_reset_flag = false;
    }

    //清除整帧缓存
    for(uint8_t i = 0; i < RGB_LED_NUM; i++)
    {
        rgb_colorful_buffer_set(i, 0, 0, 0);
    }

    uint8_t need_regen = 0;

    //更新每一个色块
    for(uint8_t i = 0; i < BLOCK_COUNT; i++)
    {
        if(!blk[i].active) continue;

        //移动
        if(blk[i].dir == 1)
        {
            blk[i].y -= MOVE_STEP;
            //碰到顶部边界
            if(blk[i].y <= 0)
            {
                blk[i].y = 0;
                blk[i].dir = 0;
                blk[i].loop_cnt++;
                if(blk[i].loop_cnt >=15)
                {
                    need_regen = 1;
                }
            }
        }
        else
        {
            blk[i].y += MOVE_STEP;
            //碰到底部边界
            if( (blk[i].y + BLOCK_LEN) >= RGB_LED_NUM )
            {
                blk[i].y = RGB_LED_NUM - BLOCK_LEN;
                blk[i].dir = 1;
                blk[i].loop_cnt++;
                if(blk[i].loop_cnt >=15)
                {
                    need_regen = 1;
                }
            }
        }

        //绘制色块：长度BLOCK_LEN=6
        unsigned char r,g,b;
        hsv_to_rgb(&r, &g, &b, blk[i].hue, 100, 100);
        for(uint8_t off = 0; off < BLOCK_LEN; off++)
        {
            int16_t pos = blk[i].y + off;
            if(pos >=0 && pos < RGB_LED_NUM)
            {
                rgb_colorful_buffer_set((uint8_t)pos, r, g, b);
            }
        }
    }

    //循环3次全部完成，重新生成一组色块
    if(need_regen)
    {
        for(uint8_t i = 0; i < BLOCK_COUNT; i++)
        {
            blk[i].y = rand() % (RGB_LED_NUM - BLOCK_LEN);
            blk[i].hue = rand() % 360;
            blk[i].dir = 1;
            blk[i].loop_cnt = 0;
        }
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 5 + 20);
}


//场景7：约会
void  wlt_yuehui(void)
{
    static u32 step_count = 0;
    u16 current_hue = 0;
    u8 current_saturation;
    u8 current_brightness = 100; // 最大亮度
    u32 progress;
    int i;
    
    // 检查是否是新下发的指令
    if (scene_reset_flag) {
        step_count = 0;
        scene_reset_flag = false;
    }
    
    // 计算当前进度 (0-240步，总时间12秒)
    progress = step_count;
    if (progress >= 240) {
        step_count = 0;
        progress = 0;
    }
    
    // 颜色过渡逻辑：白色->红色->白色
    // 白色：饱和度0；红色：色相0°，饱和度100
    // 时间分配：红色时间长(8秒)，白色时间短(2秒×2段)
    
    if (progress <= 40) {
        // 第一阶段：白色->红色 (0-40步，2秒)
        // 快速从白色过渡到红色
        current_saturation = (progress * 100) / 40; // 0 -> 100
        current_hue = 0; // 固定红色色相
    } else if (progress <= 200) {
        // 第二阶段：保持红色 (41-200步，8秒)
        // 红色持续时间较长
        current_saturation = 100; // 最大饱和度
        current_hue = 0; // 红色色相
    } else {
        // 第三阶段：红色->白色 (201-240步，2秒)
        // 快速从红色过渡到白色
        current_saturation = 100 - ((progress - 200) * 100) / 40; // 100 -> 0
        current_hue = 0; // 固定红色色相
    }
    
    // 将所有LED设置为当前颜色
    for (i = 0; i < RGB_LED_NUM; i++) {
        hsv_to_rgb(&sr[i], &sg[i], &sb[i], current_hue, current_saturation, current_brightness);
        rgb_colorful_buffer_set(i, sr[i], sg[i], sb[i]);
    }
    
    // 同步输出RGB值
    rgb_value_sync();
    
    // 无需额外延时，依赖线程循环的50ms延迟
    
    // 增加步数
    step_count++;
}

//=============================================


typedef struct {
    uint8_t y;                  //y坐标
    uint8_t fadingIn;              // 0=淡入,1=保持,2=淡出,3=等待
	uint8_t active;
	uint8_t triggered;
	uint16_t hue;
	int16_t brightness;
	uint8_t timer;
	uint8_t holdCounter;
    uint8_t waitCounter;
    uint8_t startDelay;
	// uint8_t r,g,b;
} animation_effect_t;

#define MAX_ANIMATION     20
#define OFFSET_START      0
animation_effect_t        effects[MAX_ANIMATION];

//---------------------模式8 星空（随机闪）-------------------------------------/
#define STAR_COUNT      10
#define BASE_BLUE       60
#define FADE_STEP       5
#define HOLD_FRAMES     25
#define MIN_DIST_Y      3        //星星之间Y轴最小间隔，至少隔3个点

#define stars(i)           effects[OFFSET_START + i]

//一维：检查y位置是否与其他星星距离足够远，去掉浮点sqrt
static int is_pos_available(uint8_t new_y, int exclude_idx)
{
    for(int i = 0; i < STAR_COUNT; i++)
    {
        if(i == exclude_idx) continue;
        if(stars(i).fadingIn == 3) continue;

        int diff = abs((int)new_y - (int)stars(i).y);
        if(diff < MIN_DIST_Y)
        {
            return 0;
        }
    }
    return 1;
}


//模式8：星空（随机闪）
void star_twinkle( void )
{
    if(scene_reset_flag)
    {
        for (int i = 0; i < STAR_COUNT; i++)
        {
            uint8_t try_y;

            int attempts = 0;
			do
			{
				try_y = rand() % RGB_LED_NUM;
				attempts++;
			} while(!is_pos_available(try_y, i) && attempts < 50);
            
            stars(i).y = try_y;
            stars(i).brightness = 0;
            stars(i).fadingIn = 0;
            stars(i).holdCounter = 0;
            stars(i).waitCounter = 0;
            stars(i).startDelay = (uint8_t)(i * 15);
        }
        scene_reset_flag = false;
    }

    //更新星星状态机
    for (int i = 0; i < STAR_COUNT; i++)
    {
        if (stars(i).startDelay > 0)
        {
            stars(i).startDelay--;
            continue;
        }

        switch (stars(i).fadingIn)
        {
            case 0: //淡入
                stars(i).brightness += FADE_STEP;
                if (stars(i).brightness >= 255)
                {
                    stars(i).brightness = 255;
                    stars(i).fadingIn = 1;
                    stars(i).holdCounter = HOLD_FRAMES + (rand() % 15);
                }
                break;
            case 1: //保持
                stars(i).holdCounter--;
                if (stars(i).holdCounter <= 0)
                {
                    stars(i).fadingIn = 2;
                }
                break;
            case 2: //淡出
                stars(i).brightness -= FADE_STEP;
                if (stars(i).brightness <= 0)
                {
                    stars(i).brightness = 0;
                    stars(i).fadingIn = 3;
                    stars(i).waitCounter = 20 + (rand() % 40);
                }
                break;
            case 3: //等待，分配新y位置
                stars(i).waitCounter--;
                if (stars(i).waitCounter <= 0)
                {
                    uint8_t new_y;
                    int attempts = 0;
                    do
                    {
                        new_y = rand() % RGB_LED_NUM;
                        attempts++;
                    } while(!is_pos_available(new_y, i) && attempts < 50);

                    stars(i).y = new_y;
                    stars(i).fadingIn = 0;
                    stars(i).brightness = 0;
                    stars(i).holdCounter = 0;
                }
                break;

            default:
                break;
        }
    }

    //填充深蓝色背景
    for(uint8_t y = 0; y < RGB_LED_NUM; y++)
    {
        rgb_colorful_buffer_set(y, 0, 0, BASE_BLUE);
    }

    //绘制星星
    for (int i = 0; i < STAR_COUNT; i++)
    {
        if (stars(i).startDelay > 0) continue;
        if (stars(i).fadingIn == 3) continue;

        int16_t br = stars(i).brightness;
        if (br < 10) continue;

        rgb_colorful_buffer_set(stars(i).y, (uint8_t)br, (uint8_t)br, (uint8_t)br);
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 10 + 10);

}

//-----------------------------------------------------------------
#define romance(i)           effects[OFFSET_START + i]

#define GROUP_COUNT      10
#define FADE_STEP        5
#define HOLD_FRAMES      25
#define MIN_GROUP_DIST_Y 4        //两组起始Y最小间隔
#define GROUP_LED_CNT    3        //每组连续3个LED

//检查新起始y位置是否和其他星组保持足够距离
static int group_pos_available(uint8_t start_y, int exclude_idx)
{
    for(int i = 0; i < GROUP_COUNT; i++)
    {
        if(i == exclude_idx) continue;
        if(romance(i).fadingIn == 3) continue;

        int diff = abs((int)start_y - (int)romance(i).y);
        if(diff < MIN_GROUP_DIST_Y)
        {
            return 0;
        }
    }
    return 1;
}

//模式9：浪漫
void wlt_romance(void)
{
	if(scene_reset_flag)
    {
        for (int i = 0; i < GROUP_COUNT; i++)
        {
            uint8_t try_start_y;
            int attempts = 0;
            do
            {
                try_start_y = rand() % (RGB_LED_NUM - GROUP_LED_CNT);
                attempts++;
            } while(!group_pos_available(try_start_y, i) && attempts < 50);
            
            romance(i).y = try_start_y;
            romance(i).brightness = 0;
            romance(i).fadingIn = 0;
            romance(i).holdCounter = 0;
            romance(i).waitCounter = 0;
            romance(i).startDelay = (uint8_t)(i * 12);
            romance(i).hue = rand() % 360;
            romance(i).active = 1;
            romance(i).triggered = 0;
            romance(i).timer = 0;
        }
        scene_reset_flag = false;
    }

    //更新星组状态机
    for (int i = 0; i < GROUP_COUNT; i++)
    {
        if (romance(i).startDelay > 0)
        {
            romance(i).startDelay--;
            continue;
        }

        switch (romance(i).fadingIn)
        {
            case 0: //淡入
                romance(i).brightness += FADE_STEP;
                if (romance(i).brightness >= 255)
                {
                    romance(i).brightness = 255;
                    romance(i).fadingIn = 1;
                    romance(i).holdCounter = HOLD_FRAMES + (rand() % 15);
                }
                break;
            case 1: //保持
                romance(i).holdCounter--;
                if (romance(i).holdCounter <= 0)
                {
                    romance(i).fadingIn = 2;
                }
                break;
            case 2: //淡出
                romance(i).brightness -= FADE_STEP;
                if (romance(i).brightness <= 0)
                {
                    romance(i).brightness = 0;
                    romance(i).fadingIn = 3;
                    romance(i).waitCounter = 20 + (rand() % 40);
                }
                break;
            case 3: //等待，分配新起始y + 新随机色相
                romance(i).waitCounter--;
                if (romance(i).waitCounter <= 0)
                {
                    uint8_t new_start_y;
                    int attempts = 0;
                    do
                    {
                        new_start_y = rand() % (RGB_LED_NUM - GROUP_LED_CNT);
						attempts++;
                    } while(!group_pos_available(new_start_y, i) && attempts < 50);

                    romance(i).y = new_start_y;
                    romance(i).hue = rand() % 360;
                    romance(i).fadingIn = 0;
                    romance(i).brightness = 0;
                    romance(i).holdCounter = 0;
                }
                break;

            default:
                break;
        }
    }

    //1.填充粉色背景 R=255 G=0 B=100
    for(uint8_t y = 0; y < RGB_LED_NUM; y++)
    {
        rgb_colorful_buffer_set(y, 255, 0, 100);
    }

    //2.绘制每组连续3个LED，Alpha透明叠加，直接使用固定背景，不再调用rgb_colorful_buffer_get
    uint8_t r_star,g_star,b_star;
    const uint8_t bgR = 255;
    const uint8_t bgG = 0;
    const uint8_t bgB = 100;

    for (int i = 0; i < GROUP_COUNT; i++)
    {
        if (romance(i).startDelay > 0) continue;
        if (romance(i).fadingIn == 3) continue;

        int16_t br = romance(i).brightness;
        if (br < 8) continue;

        // H转RGB，S=255 V=255
        hsv_to_rgb(&r_star, &g_star, &b_star, romance(i).hue, 100, 100);

        for(uint8_t off = 0; off < GROUP_LED_CNT; off++)
        {
            uint8_t pos = romance(i).y + off;

            //Alpha透明叠加：背景固定R255 G0 B100
            uint16_t newR = bgR + ((uint16_t)r_star * br)/255;
            uint16_t newG = bgG + ((uint16_t)g_star * br)/255;
            uint16_t newB = bgB + ((uint16_t)b_star * br)/255;

            if(newR>255) newR=255;
            if(newG>255) newG=255;
            if(newB>255) newB=255;

            rgb_colorful_buffer_set(pos, (uint8_t)newR, (uint8_t)newG, (uint8_t)newB);
        }
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 20 + 2);
}


//模式10：迪斯科
// 逻辑：
// 1.随机生成一组颜色，S=100, V=100
// 2.底部、顶部各连续3点同色，相向而行，每次步进3点，跑2个循环
// 3.跑完2循环后整灯快速闪3下
// 4.重复1~3
void  wlt_disco_mode(void)
{
	uint16_t i, k;
    static uint8_t state;       // 0:生成颜色 1:移动阶段 2:闪烁阶段
    static uint16_t hue;
    static uint8_t r, g, b;
    static int16_t headBot;
    static int16_t headTop;
    static uint8_t moveLoopCnt;
    static uint8_t flashCnt;
    static bool flashOn;

    //场景复位
    if(scene_reset_flag)
    {
        scene_reset_flag = 0;
        state = 0;
        moveLoopCnt = 0;
        flashCnt = 0;
        flashOn = false;
    }

    switch(state)
    {
        case 0:
        {
            //随机色相 S=100 V=100
            hue = rand() % 360;
            hsv_to_rgb(&r, &g, &b, hue, 100, 100);
            headBot = 0;
            headTop = RGB_LED_NUM - 1;
            moveLoopCnt = 0;
            state = 1;
            break;
        }
        case 1:
        {
            //清空缓冲区
            for(i = 0; i < RGB_LED_NUM; i++)
            {
                rgb_colorful_buffer_set(i, 0, 0, 0);
            }

            //底部连续3点
            for(k = 0; k < 3; k++)
            {
                int16_t p = headBot + k;
                if(p >= 0 && p < RGB_LED_NUM)
                {
                    rgb_colorful_buffer_set((uint16_t)p, r, g, b);
                }
            }
            //顶部连续3点
            for(k = 0; k < 3; k++)
            {
                int16_t p = headTop - k;
                if(p >= 0 && p < RGB_LED_NUM)
                {
                    rgb_colorful_buffer_set((uint16_t)p, r, g, b);
                }
            }

            rgb_value_sync();
            wlt_ms_delay(magic_rate / 10 + 1);

            //步进+3 / -3
            headBot += 3;
            headTop -= 3;

            //一轮走完：两头全部跑出灯带
            if(headBot >= RGB_LED_NUM && headTop < 0)
            {
                moveLoopCnt++;
                if(moveLoopCnt >= 2)
                {
                    flashCnt = 0;
                    flashOn = true;
                    state = 2;
                }
                else
                {
                    headBot = 0;
                    headTop = RGB_LED_NUM - 1;
                }
            }
            break;
        }
        case 2:
        {
            if(flashOn)
            {
                for(i = 0; i < RGB_LED_NUM; i++)
                {
                    rgb_colorful_buffer_set(i, r, g, b);
                }
            }
            else
            {
                for(i = 0; i < RGB_LED_NUM; i++)
                {
                    rgb_colorful_buffer_set(i, 0, 0, 0);
                }
            }
            rgb_value_sync();
            wlt_ms_delay(magic_rate / 12 + 1);
            flashOn = !flashOn;

            if(!flashOn)
            {
                flashCnt++;
                if(flashCnt >= 3)
                {
                    state = 0;
                }
            }
            break;
        }
    }
}

//模式11 ： 跳变彩虹     		用中间变量  sr sb sg
void  colorful_rainbow_run(void)
{
	static uint16_t hue_offset = 0;  //彩虹色相偏移，用来滚动

    if(scene_reset_flag)
    {
        hue_offset = 0;
        scene_reset_flag = false;
    }

    // 逐点生成彩虹，色相随y位置渐变，hue_offset反向，彩带向下移动
    for(uint8_t y = 0; y < RGB_LED_NUM; y++)
    {
        // 把 +hue_offset 改成 -hue_offset，取模360实现反向滚动
        uint16_t h = ( (uint16_t)y * 360 / RGB_LED_NUM - hue_offset + 360 ) % 360;
        uint8_t r,g,b;
        // S=100, V=100
        hsv_to_rgb(&r, &g, &b, h, 100, 100);
        rgb_colorful_buffer_set(y, r, g, b);
    }

    hue_offset = (hue_offset + 6) % 360;

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 20 + 1);
}

//---------------------------------------------------
#define SEG        12
#define PER        3

// 颜色序列：红 黑 黄 黑 蓝 黑 白 黑 粉 黑
const uint8_t segColor[10][3] = {
  {255,   0,   0},
  {0,     0,   0},
  {255, 220,   0},
  {0,     0,   0},
  {0,    80, 255},
  {0,     0,   0},
  {255, 255, 255},
  {0,     0,   0},
  {255, 100, 180},
  {0,     0,   0}
};

// 获取映射后的RGB颜色
static void getMappedColor(int8_t offset, uint8_t seg, uint8_t *r, uint8_t *g, uint8_t *b)
{
  int idx = seg - offset;
  idx = idx % 10;
  if(idx < 0) idx += 10;
  *r = segColor[(uint8_t)idx][0];
  *g = segColor[(uint8_t)idx][1];
  *b = segColor[(uint8_t)idx][2];
}

//模式13：圣诞夜
void wlt_Christmas_mode(void)
{
	// 颜色带偏移
	static int8_t colorOffset = 0;
	// 状态：0=向上跳闪, 1=向下跳闪, 2=向上流动, 3=向下流动
	static uint8_t state = 0;
	static uint8_t step  = 0;
	static uint8_t repeat = 0;

    uint8_t r,g,b;

    //场景复位
    if(scene_reset_flag)
    {
        scene_reset_flag = 0;
        colorOffset = 0;
        state = 0;
        step = 0;
        repeat = 0;
    }

    if (state == 0)
    {
        //向上跳闪，整体上移一段，5次
        for (uint8_t s = 0; s < SEG; s++)
        {
            getMappedColor(colorOffset, s, &r, &g, &b);
            for (uint8_t k = 0; k < PER; k++)
            {
                rgb_colorful_buffer_set(s * PER + k, r, g, b);
            }
        }
        step++;
        if (step >= 1)
        {
            step = 0;
            colorOffset++;
            repeat++;
            if (repeat >= 5)
            {
                repeat = 0;
                state = 1;
            }
        }
    }
    else if (state == 1)
    {
        //向下跳闪，整体下移一段，5次
        for (uint8_t s = 0; s < SEG; s++)
        {
            getMappedColor(colorOffset, s, &r, &g, &b);
            for (uint8_t k = 0; k < PER; k++)
            {
                rgb_colorful_buffer_set(s * PER + k, r, g, b);
            }
        }
        step++;
        if (step >= 1)
        {
            step = 0;
            colorOffset--;
            repeat++;
            if (repeat >= 5)
            {
                repeat = 0;
                state = 2;
            }
        }
    }
    else if (state == 2)
    {
        //向上流动，整组颜色一起上移，5次
        for (uint8_t s = 0; s < SEG; s++)
        {
            getMappedColor(colorOffset, s, &r, &g, &b);
            for (uint8_t k = 0; k < PER; k++)
            {
                rgb_colorful_buffer_set(s * PER + k, r, g, b);
            }
        }
        step++;
        if (step >= 2)
        {
            step = 0;
            colorOffset++;
            repeat++;
            if (repeat >= 5)
            {
                repeat = 0;
                state = 3;
            }
        }
    }
    else if (state == 3)
    {
        //向下流动，整组颜色一起下移，5次
        for (uint8_t s = 0; s < SEG; s++)
        {
            getMappedColor(colorOffset, s, &r, &g, &b);
            for (uint8_t k = 0; k < PER; k++)
            {
                rgb_colorful_buffer_set(s * PER + k, r, g, b);
            }
        }
        step++;
        if (step >= 2)
        {
            step = 0;
            colorOffset--;
            repeat++;
            if (repeat >= 5)
            {
                repeat = 0;
                state = 0;
            }
        }
    }

	rgb_value_sync();
    wlt_ms_delay(magic_rate / 20 + 40);

}


//模式 ： 流星雨  初始化后直接流动即可
void  colorful_meteor_init(void)
{
	 u8 i=0;						
	 hsv_h_t  sh=100;
	 hsv_s_t ss=100;
     hsv_s_t sh1[3] = {0,120,230};// 8, 20,  30,    40 ,  50,  75,  70,80,   100  
	 hsv_v_t sv[] = {																
		0,    0, 0,    0,    0  ,   0 ,     0,  0,    15, 20,  100,   20 ,  100,  20, 100, 20,   100, 
		0,    0, 0,    0,    0  ,   0 ,      0,  0,   15, 20,  100,   20 ,  100,  20, 100, 20,   100, 
		 0,    0, 0,    0,    0  ,   0 ,     0,  0,   15, 20,  100,   20 ,  100,  20, 100, 20,   100
	};//亮度变化顺时针流星 
	 for (i=0;i<RGB_LED_NUM_INCREASE;i++)
	 {
//颜色赋值
		sh+=10;
		hsv_to_rgb(&r, &g, &b, sh, ss ,sv[i]);
		rgb_colorful_buffer_set(i, r,g, b); //写入当前点rgb 
	 }
	 rgb_value_sync();//闪一次	 

}


//模式14：流水
void wlt_runningwater_mode(void)
{
	static uint16_t shift = 0;

   if(scene_reset_flag)
    {
        shift = 0;
        //清屏
        for(uint8_t y = 0; y < RGB_LED_NUM; y++)
        {
            rgb_colorful_buffer_set(y, 0, 0, 0);
        }
        scene_reset_flag = false;
    }

    //清空缓冲区
    for(uint8_t y = 0; y < RGB_LED_NUM; y++)
    {
        rgb_colorful_buffer_set(y, 0, 0, 0);
    }

    for(uint8_t i = 0; i < RGB_LED_NUM; i++)
    {
        int16_t basePos = i - shift;
        if(basePos < 0)
        {
            basePos += RGB_LED_NUM;
        }

        uint8_t brightness = 0;
        uint8_t r,g,b;

        if(basePos >= 0 && basePos < 12)
        {
            //蓝色段 1~12点
            uint8_t p = basePos;
            if(p < 6)
                brightness = p * (255 / 6);
            else
                brightness = (11 - p) * (255 / 6);
            r = 0;
            g = 0;
            b = brightness;
        }
        else if(basePos >= 12 && basePos < 24)
        {
            //青色段 13~24点
            uint8_t p = basePos - 12;
            if(p < 6)
                brightness = p * (255 / 6);
            else
                brightness = (11 - p) * (255 / 6);
            r = 0;
            g = brightness;
            b = brightness;
        }
        else
        {
            //白色段 25~36点
            uint8_t p = basePos - 24;
            if(p < 6)
                brightness = p * (255 / 6);
            else
                brightness = (11 - p) * (255 / 6);
            r = brightness;
            g = brightness;
            b = brightness;
        }

        rgb_colorful_buffer_set(i, r, g, b);
    }

    shift = (shift + 1) % RGB_LED_NUM;

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 20 + 5);
}

//-------------------------------------------------------
//炫彩分段向上流动，6点一段，颜色：红、绿、蓝、橙、紫、粉、白
#define SEG_LEN         6
#define COLOR_CNT       7

typedef struct{
    uint8_t r,g,b;
}RGB_t;
const RGB_t colorTable[COLOR_CNT] = {
    {255,0,0},    //红
    {0,255,0},    //绿
    {0,0,255},    //蓝
    {255,128,0},  //橙
    {128,0,255},  //紫
    {255,0,128},  //粉
    {255,255,255} //白
};

//模式20：炫彩 
void wlt_Colorful_mode(void)
{
	static uint16_t shift = 0;
	
	if(scene_reset_flag)
    {
        shift = 0;
        //清屏
        for(uint8_t y = 0; y < RGB_LED_NUM; y++)
        {
            rgb_colorful_buffer_set(y, 0, 0, 0);
        }
        scene_reset_flag = false;
    }

    //清空缓冲区
    for(uint8_t y = 0; y < RGB_LED_NUM; y++)
    {
        rgb_colorful_buffer_set(y, 0, 0, 0);
    }

    for(uint8_t i = 0; i < RGB_LED_NUM; i++)
    {
        int16_t srcPos = i - shift;
        if(srcPos < 0)
        {
            srcPos += RGB_LED_NUM;
        }
        uint8_t segId = srcPos / SEG_LEN;
        uint8_t colorIdx = segId % COLOR_CNT;
        RGB_t color = colorTable[colorIdx];
        rgb_colorful_buffer_set(i, color.r, color.g, color.b);
    }

    shift = (shift + 1) % RGB_LED_NUM;

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 20 + 5);
}



//模式21：柔和
void wlt_gentle_mode(void)
{
	u8 i;
	static u16 hue = 0;  // 当前色相，每步递减1°
	static u16 step = 0;

	// 检查新指令
	if (scene_reset_flag || LOCAL_MAGIC_MODE == 0 || sg_light_ctrl_data.magicunit != 21) {
		hue = 0;   // 从0°(红)开始
		step = 0;
		scene_reset_flag = false;
		return;
	}

	// 每步递减1°，0°时直接绕回359°，色相环无缝衔接
	if (hue == 0) {
		hue = 359;
	} else {
		hue--;
	}

	// 12颗灯珠颜色完全相同，亮度100%
	u8 r, g, b;
	hsv_to_rgb(&r, &g, &b, hue, 100, 100);
	for (i = 0; i < RGB_LED_NUM; i++) {
		rgb_colorful_buffer_set(i, r, g, b);
	}

	rgb_value_sync();

	// 延时约100ms
	wlt_ms_delay(100);

	step++;
}


// 结婚纪念日心跳：红色快速淡入到顶，瞬间熄灭；下24点、上24点交替切换
void wlt_wedding_mode(void)
{
	uint16_t i;
    static int16_t alpha;   // 红色透明度 0~255
    static uint8_t state;   // 0=淡入，1=熄灭等待切换
    static uint8_t activeZone;     // 0=下段(0~23)，1=上段(12~35)

    if (scene_reset_flag)
    {
        scene_reset_flag = 0;
        alpha = 0;
        state = 0;
        activeZone = 0;
    }

    if(state == 0)
    {
        // 快速淡入
        alpha += 12;
        if(alpha >= 255)
        {
            alpha = 255;
            state = 1; // 到最大值，直接切等待熄灭切换
        }
    }
    else
    {
        // 立刻清零熄灭，然后切换区域
        alpha = 0;
        state = 0;
        activeZone = !activeZone;
    }

    // 渲染：紫色背景(100,0,100)，红色叠加
    for (i = 0; i < RGB_LED_NUM; i++)
    {
        uint8_t r, g, b;
        uint8_t inZone;

        if (activeZone == 0)
        {
            inZone = (i <= 23) ? 1 : 0;  // 下24点 0~23
        }
        else
        {
            inZone = (i >= 12) ? 1 : 0;  // 上24点 12~35
        }

        if (inZone)
        {
            r = (uint8_t)(((uint32_t)100 * (255 - alpha) + (uint32_t)255 * alpha) / 255);
            g = 0;
            b = (uint8_t)(((uint32_t)100 * (255 - alpha) + (uint32_t)0 * alpha) / 255);
        }
        else
        {
            r = 100;
            g = 0;
            b = 100;
        }

        rgb_colorful_buffer_set(i, r, g, b);
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 100 + 1);
}

//----------------------------------------------------
#define MAX_SNOWFLAKES  12
#define FADE_IN_STEP    16
#define FADE_OUT_STEP   16
#define TRIGGER_LUM     128
#define BG_BLUE_LIGHT   50

#define FULL_IN_FRAMES  ((255 + FADE_IN_STEP - 1) / FADE_IN_STEP)
#define SPAWN_COOL_FRAMES (FULL_IN_FRAMES * 6)

// #define SNOW_SATURATION 100
// #define SNOW_VALUE      100

#define DISPLAY_MATRIX_WIDTH     1
#define DISPLAY_MATRIX_HEIGHT    36

static uint16_t spawnCoolTimer = 0;

#define snowflakes(i)           effects[OFFSET_START + i]

// 检查该y位置是否已有雪花(1列x恒等于0)
static int pos_has_snow(int y)
{
    for (int i = 0; i < MAX_SNOWFLAKES; i++)
    {
        if (snowflakes(i).active && snowflakes(i).y == y)
            return 1;
    }
    return 0;
}

//1列没有多列，该函数直接返回0（占位兼容原算法）
static int col_has_any_snow(void)
{
    for (int i = 0; i < MAX_SNOWFLAKES; i++)
    {
        if (snowflakes(i).active)
            return 1;
    }
    return 0;
}

//创建雪花，x固定=0
static int create_snow(int ty)
{
    if (pos_has_snow(ty))
        return 0;

    for (int i = 0; i < MAX_SNOWFLAKES; i++)
    {
        if (!snowflakes(i).active)
        {
            snowflakes(i).active = 1;
            snowflakes(i).y = ty;
            snowflakes(i).brightness = 1;
            snowflakes(i).fadingIn = 1;
            snowflakes(i).triggered = 0;
            snowflakes(i).holdCounter = 0;
			snowflakes(i).hue = 0;
            return 1;
        }
    }
    return 0;
}

//顶部生成雪花，y=0
static void try_spawn_top_snow(void)
{
    if (spawnCoolTimer > 0)
        return;

    if(create_snow(0))
    {
        spawnCoolTimer = SPAWN_COOL_FRAMES;
    }
}

static void update_snowflakes(void)
{
    if (spawnCoolTimer > 0)
        spawnCoolTimer--;

    try_spawn_top_snow();

    //亮度更新 淡入淡出
    for (int i = 0; i < MAX_SNOWFLAKES; i++)
    {
        animation_effect_t* sf = &effects[OFFSET_START + i];
        if (!sf->active)
            continue;

        if (sf->fadingIn)
        {
            sf->brightness += FADE_IN_STEP;
            if (sf->brightness >= 255)
            {
                sf->brightness = 255;
                sf->fadingIn = 0;
            }
        }
        else
        {
            sf->brightness -= FADE_OUT_STEP;
            if (sf->brightness <= 0)
            {
                sf->brightness = 0;
                sf->active = 0;
            }
        }
    }

    //向下触发新雪花
    for (int i = 0; i < MAX_SNOWFLAKES; i++)
    {
        animation_effect_t* sf = &effects[OFFSET_START + i];
        if (!sf->active || sf->triggered || !sf->fadingIn)
            continue;

        int ny = sf->y + 1;
        if (ny >= DISPLAY_MATRIX_HEIGHT)
            continue;

        if (sf->brightness >= TRIGGER_LUM)
        {
            create_snow(ny);
            sf->triggered = 1;
        }
    }
}


//模式23 雪花
void wlt_snowflakes_mode(void)
{
    if(scene_reset_flag)
    {
        for(int i = 0; i < MAX_ANIMATION; i++)
        {
            effects[i].active = 0;
        }
        spawnCoolTimer = 0;

		// memset(effects, 0, sizeof(effects));

        for(uint8_t i = 0; i < RGB_LED_NUM; i++)
        {
            rgb_colorful_buffer_set(i,0,0,0);
        }
        scene_reset_flag = false;
    }

    update_snowflakes();

    //绘制深蓝色背景
    for(uint8_t y = 0; y < DISPLAY_MATRIX_HEIGHT; y++)
    {
        rgb_colorful_buffer_set(y, 0, 0, BG_BLUE_LIGHT);
    }

    //渲染雪花
    for (int i = 0; i < MAX_SNOWFLAKES; i++)
    {
        animation_effect_t* sf = &effects[OFFSET_START + i];
        if (!sf->active || sf->brightness <= 0)
            continue;

        uint8_t br = (uint8_t)sf->brightness;
        uint8_t bgB = BG_BLUE_LIGHT;

        unsigned char r,g,b;
		r = 255;
		g = 255;
		b = 255;
        // hsv_to_rgb(&r,&g,&b, sf->hue, SNOW_SATURATION, SNOW_VALUE);

        //背景与雪花颜色混合
        uint8_t out_r = (0 * (255 - br) + r * br) / 255;
        uint8_t out_g = (0 * (255 - br) + g * br) / 255;
        uint8_t out_b = (bgB * (255 - br) + b * br) / 255;

        rgb_colorful_buffer_set(35-sf->y, out_r, out_g, out_b);
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 100 + 1);
}

// //-----------------------------------------------------
// //-----------------------------------------------------
// #define P      6          // 逻辑点数
// #define PER    6          // 每点 LED 数

// // —— 可调参数 ——
// #define BLACKOUT  55      // L1 挣扎熄灭概率 %（L2×1.8，L3×0.3）
// #define PEAK      50      // 挣扎峰值亮度 %
// #define LINK      1.5f    // 链式联动强度（0~2）
// #define SURGE     0.5f    // 火根脉冲强度（0~1）

// // 1800K 超暖火焰色
// #define C_R 255
// #define C_G 25
// #define C_B 5

// float cur[P], tgt[P], prev[P];   // 当前/目标/上一帧亮度
// uint8_t  blackLeft[P];              // 熄灭剩余帧数
// uint8_t  wait[P];                   // 距下次换目标的帧数
// float pulse[P];                  // 脉冲（从L4/L5向下传递）

// // 两个循环：火根(L4/L5) / 末端L0
// uint8_t  cycT[2], cycDur[2];
// float cycPk[2];

// // 随机函数
// uint8_t rndL(uint8_t a, uint8_t b)
// {
//     return a + (rand() % (b - a));
// }
// float rndF(float a, float b)
// {
//     return a + (b - a) * (rand() % 1000) / 1000.0f;
// }

// // 循环推进：返回当前亮度；restart 时刷新时长/峰值
// // k=0：根部 L4/L5；k=1：末端 L0
// float stepCyc(uint8_t k)
// {
//     if (++cycT[k] >= cycDur[k])
//     {
//         cycT[k] = 0;
//         if(k == 0){
//             cycPk[k] = rndF(0.7f, 1.0f);          // L4/L5根部 0.7~1.0
//         }else{
//             cycPk[k] = rndF(0.4f, 1.0f);          // L0末端 0.4~1.0
//         }
//         cycDur[k] = rndL(8, 18);
//         return 0.0f;                                           // 到峰值立刻熄灭
//     }
//     float e = (float)cycT[k] / (float)cycDur[k];
//     return cycPk[k] * (1 - (1 - e) * (1 - e));            // ease-out 淡入
// }

// // 逻辑点亮度 → 写入rgb缓存（组内6颗同亮）
// void paint(uint8_t p, float lv)
// {
//     if(lv < 0.0f) lv = 0.0f;
//     if(lv > 1.0f) lv = 1.0f;
//     uint8_t b = (uint8_t)(lv * 255.0f);
//     uint8_t r = (C_R * b) / 255;
//     uint8_t g = (C_G * b) / 255;
//     uint8_t bl = (C_B * b) / 255;
//     for (uint8_t k = 0; k < PER; k++)
//     {
//         uint16_t ledIdx = p * PER + k;
//         rgb_colorful_buffer_set(ledIdx, r, g, bl);
//     }
// }

// void fireInit(void)
// {
//     for (uint8_t i = 0; i < P; i++)
//     {
//         cur[i] = 0.0f;
//         tgt[i] = 0.0f;
//         wait[i] = rndL(1, 8);
//         blackLeft[i] = 0;
//         pulse[i] = 0.0f;
//     }
//     cycT[0] = 0;
//     cycT[1] = 0;
//     scene_reset_flag = 0;
// }


// //模式24：火焰
// void wlt_fire_mode (void )
// {
// 	// 场景复位检测
//     if(scene_reset_flag != 0)
//     {
//         fireInit();
//     }

//     // —— 两个循环：根部 L4/L5（点火源，激起向下脉冲）、末端 L0 ——
//     float rootV = stepCyc(0);
//     float tipV = stepCyc(1);

//     // L4 L5同步为根部亮度
//     cur[4] = cur[5] = rootV;

//     // 根部爆亮瞬间 → 给下方 L3/L2/L1 向下衰减的脉冲
//     if (rootV == 0.0f)
//     {
//         float s = SURGE * rndF(0.5f, 1.0f);
//         // L3(i=3),L2(i=2),L1(i=1)，离根部越远脉冲越弱
//         for (int8_t i = 3; i >= 1; i--)
//         {
//             pulse[i] += s / (float)(5 - i);
//         }
//     }

//     // —— L3 L2 L1：链式联动【向下传播：取上方 i+1 的上一帧亮度】——
//     for (int8_t i = 3; i >= 1; i--)
//     {
//         float above = prev[i + 1];          // 取上方逻辑点（火焰来源方向）

//         // 熄灭期 → 复亮时立刻蹿高，并拉下灯一把
//         if (blackLeft[i])
//         {
//             tgt[i] = 0.0f;
//             if (--blackLeft[i] == 0)
//             {
//                 tgt[i] = rndF(0.5f, 1.0f) * PEAK / 100.0f;
//                 if (i > 1) // 还不是最下端L1，可以向下拉动下一级
//                 {
//                     float tmpVal = rndF(0.55f, 1.0f) * PEAK / 100.0f;
//                     if(tmpVal > tgt[i-1])
//                     {
//                         tgt[i - 1] = tmpVal;
//                     }
//                 }
//             }
//         }
//         // 到点换目标：熄灭概率随上方亮度调制（上方亮，本级不容易灭）
//         else if (--wait[i] == 0)
//         {
//             float bo = (float)BLACKOUT / 100.0f;
//             if(i == 2) bo *=1.8f;
//             else if(i ==3) bo *=0.3f;

//             float tmp = 1 + 1.4f * LINK * (0.45f - above);
//             if(tmp <0.15f) tmp =0.15f;
//             if(tmp>2.5f) tmp=2.5f;
//             bo *= tmp;

//             if ((rand()%100) < (bo * 100))
//             {
//                 blackLeft[i] = rndL(1, 5);   // 挣扎熄灭
//             }
//             else
//             {
//                 tgt[i] = rndF(0.20f, (float)PEAK / 100.0f);
//             }
//             wait[i] = rndL(2, 8);
//         }

//         // 目标 = 自身目标 + 脉冲 + 联动平移
//         float shift;
//         if(i ==3)
//             shift = LINK * 0.50f * (above - 0.45f);
//         else
//             shift = LINK * 0.35f * (above - 0.45f);

//         float eff;
//         if(blackLeft[i])
//             eff =0.0f;
//         else
//         {
//             eff = tgt[i] + pulse[i] + shift;
//             if(eff <0.0f) eff=0;
//             if(eff>1.0f) eff=1.0f;
//         }

//         // 低通：升快降慢 → 蹿亮干脆、变暗柔和
//         if(eff > cur[i])
//             cur[i] += (eff - cur[i]) * 0.45f;
//         else
//             cur[i] += (eff - cur[i]) * 0.18f;
//     }

//     // L0 末端亮度
//     cur[0] = tipV;

//     // —— 记录本帧亮度（供下帧联动）——
//     for (uint8_t i = 0; i < P; i++)
//     {
//         prev[i] = cur[i];
//     }
//     for (uint8_t i = 1; i <=3; i++)
//     {
//         pulse[i] *= 0.72f;       // 脉冲逐帧衰减
//     }

//     // —— 渲染到RGB缓存，同步输出 ——
//     for (uint8_t p = 0; p < P; p++)
//     {
//         paint(5-p, cur[p]);
//     }
//     rgb_value_sync();
    
//     // 帧延时，替换getSysMs计时，固定25ms一帧
//     wlt_ms_delay(magic_rate / 20 + 5);
// }

//模式xx：火焰 9组×4灯 共36灯，雾罩增强版 MCU硬件版
// group0=底层火根(跳动加强)，group8=顶层火尖
// 色温修改为：1800K  C_R=255，C_G=25，C_B=5

//模式xx：火焰 9组×4灯 共36灯，雾罩增强版 MCU硬件版
// group0=底层火根(跳动加强)，group8=顶层火尖
// 色温修改为：1800K  C_R=255，C_G=25，C_B=5
#define C_R 255
#define C_G 25
#define C_B 5

static inline float waveAt(float t)
{
    return 0.45f * sinf(6.2832f * 0.46f * t)
         + 0.30f * sinf(6.2832f * 0.80f * t + 1.7f)
         + 0.25f * sinf(6.2832f * 1.30f * t + 4.0f);
}

void wlt_fire_mode (void)
{
    static uint16_t frameN = 0;
    static int nextTongue = 20;
    static float cur[9];              //每组亮度
    static float nzTgt[9], nzCur[9];
    //火舌 最多3条
    static uint8_t tgH[3];
    static float   tgS[3];
    static uint8_t tgOn[3];
    //火尖断离计时器
    static uint8_t tipLeft[9];

    //基线梯度
    const float BASE[9] = {0.85, 0.85, 0.65, 0.55, 0.42, 0.36, 0.55, 0.88, 0.55};

    //可调参数
    #define WAVE_PCT    200.0f
    #define TONGUE_PCT  150.0f
    #define NOISE_PCT   30.0f
    #define TIP_PCT     100.0f

    //复位
    if(scene_reset_flag)
    {
        scene_reset_flag = 0;
        frameN = 0;
        nextTongue = 20;
        for(uint8_t g=0;g<9;g++)
        {
            cur[g] = BASE[g];
            nzTgt[g] = 0.0f;
            nzCur[g] = 0.0f;
            tipLeft[g] = 0;
        }
        for(uint8_t k=0;k<3;k++)
        {
            tgOn[k] = 0;
            tgH[k] = 0;
            tgS[k] = 0.0f;
        }
        return;
    }

    frameN++;
    float tSec = frameN / 30.0f;

    #define rndF(a,b)  ( (a) + ((b)-(a)) * (rand()%1000)/1000.0f )

    //1、火舌生成
    if(frameN >= nextTongue)
    {
        for(uint8_t k=0;k<3;k++)
        {
            if(!tgOn[k])
            {
                tgOn[k] = 1;
                tgH[k] = 0;
                tgS[k] = rndF(0.35f,1.0f);
                break;
            }
        }
        int gap = (int)( (rand()%1000) * 100.0f / TONGUE_PCT );
        nextTongue = frameN + ((gap>6)?gap:6);
    }

    //2、火舌上移 每2帧一层
    if((frameN % 2) == 0)
    {
        for(uint8_t k=0;k<3;k++)
        {
            if(tgOn[k])
            {
                tgH[k]++;
                if(tgH[k] > 8)
                {
                    tgOn[k] = 0;
                }
            }
        }
    }

    //3、火尖断离 仅 g6,g7,g8
    float tipPct = TIP_PCT / 100.0f;
    for(uint8_t g=6;g<9;g++)
    {
        if(tipLeft[g] > 0)
        {
            tipLeft[g]--;
            continue;
        }
        uint8_t p = 6 + (g - 6)*7;
        if( (rand()%100) < (int)(p * tipPct) )
        {
            tipLeft[g] = (rand() % 6) + 2;
        }
    }

    //4、逐层（每组）亮度计算
    for(uint8_t g=0;g<9;g++)
    {
        float wv = waveAt(tSec - g * 0.067f);

        //火舌贡献
        float tg = 0.0f;
        for(uint8_t k=0;k<3;k++)
        {
            if(tgOn[k] && (tgH[k]==g))
            {
                tg += tgS[k] * 0.55f * (1.0f - g * 0.06f);
            }
        }

        //乱流
        if( (rand()%100) < 20 )
        {
            nzTgt[g] = rndF(-1.0f,1.0f);
        }
        nzCur[g] += (nzTgt[g] - nzCur[g]) * 0.3f;
        float nz = nzCur[g] * (NOISE_PCT / 100.0f) * (0.10f + g * 0.022f);

        float wave_gain;
        if(g == 0)
        {
            wave_gain = 0.72f;
            nz *= 2.0f;
            tg *= 1.3f;
        }
        else
        {
            wave_gain = 0.35f * (1.0f - g * 0.03f);
        }

        float eff = BASE[g]
                  + wv * wave_gain * (WAVE_PCT / 100.0f)
                  + tg + nz;

        if(tipLeft[g] > 0)
        {
            eff *= 0.22f;
        }
        if(eff < 0.0f) eff = 0.0f;
        if(eff > 1.0f) eff = 1.0f;

        //低通
        if(g == 0)
        {
            if(eff > cur[g])
                cur[g] += (eff - cur[g]) * 0.70f;
            else
                cur[g] += (eff - cur[g]) * 0.50f;
        }
        else
        {
            if(eff > cur[g])
                cur[g] += (eff - cur[g]) * 0.40f;
            else
                cur[g] += (eff - cur[g]) * 0.25f;
        }
    }

    //5、刷buffer：每组4颗灯同亮度
    // group 0 → led 0,1,2,3
    // group 1 → led 4,5,6,7
    // ...
    // group 8 → led 32,33,34,35
    for(uint8_t g=0;g<9;g++)
    {
        uint8_t lv = (uint8_t)(cur[g] * 255.0f);
        uint16_t led_start = g * 4;
        for(uint8_t i=0;i<4;i++)
        {
            uint16_t idx = (8 - g)*4 + i;
            rgb_colorful_values[idx][0] = (C_R * lv) / 255;
            rgb_colorful_values[idx][1] = (C_G * lv) / 255;
            rgb_colorful_values[idx][2] = (C_B * lv) / 255;
        }
    }

    //同步输出
    rgb_value_sync();
    wlt_ms_delay(30);

}


//------------------------------------------------------------
//模式25：闪电
void wlt_lightning_mode(void)
{
	u8 i, j;
	static u16 step = 0;
	static u16 next_lightning = 0;  // 下一次闪电的时间

	// 检查新指令
	if (scene_reset_flag || LOCAL_MAGIC_MODE == 0 || sg_light_ctrl_data.magicunit != 25) {
		step = 0;
		next_lightning = 0;
		scene_reset_flag = false;
		return;
	}

	// 黑色背景
	for (i = 0; i < RGB_LED_NUM; i++) {
		rgb_colorful_buffer_set(i, 0, 0, 0);
	}

	// 判断是否触发闪电
	if (step >= next_lightning) {
		// 闪电参数：随机位置，大小尽量大
		u8 pos = rand() % RGB_LED_NUM;
		u8 size = 6 + (rand() % 7);  // 大小6-12（几乎全亮）
		u8 brightness = 240 + (rand() % 16);  // 亮度240-255

		// 绘制闪电（多次极快闪烁效果）
		for (j = 0; j < RGB_LED_NUM; j++) {
			// 亮
			for (i = 0; i < size; i++) {
				u8 led_pos = (pos + i) % RGB_LED_NUM;
				rgb_colorful_buffer_set(led_pos, brightness, brightness, brightness);
			}
			rgb_value_sync();
			wlt_ms_delay(5 + rand() % 10);  // 亮5-15ms

			// 检查退出
			if (LOCAL_MAGIC_MODE == 0 || sg_light_ctrl_data.magicunit != 25) return;

			// 灭
			for (i = 0; i < RGB_LED_NUM; i++) {
				rgb_colorful_buffer_set(i, 0, 0, 0);
			}
			rgb_value_sync();
			wlt_ms_delay(2 + rand() % 5);  // 灭2-7ms（极短）
		}

		// 设置下一次闪电的随机间隔（0.1-0.5秒，极短空白时间）
		next_lightning = step + 1 + (rand() % 4);
	}

	rgb_value_sync();
	wlt_ms_delay(100);
	step++;
}


//模式26：情人节
void wlt_valentine_mode(void)
{
	u8 i;
	static u16 step_count = 0;
	// 呼吸亮度表：5%-100%平滑过渡，对称呼吸，约5秒一个周期
	static const u8 breath_table[50] = {
		5,9,14,20,26,33,40,48,56,64,
		72,79,86,92,97,100,97,92,86,79,
		72,64,56,48,40,33,26,20,14,9,
		5,9,14,20,26,33,40,48,56,64,
		72,79,86,92,97,100,97,92,86,79,
		72,64,56,48,40,33,26,20,14,5
	};

	// 检查新指令
	if (scene_reset_flag || LOCAL_MAGIC_MODE == 0 || sg_light_ctrl_data.magicunit != 26) {
		step_count = 0;
		scene_reset_flag = false;
		return;
	}

	// 计算呼吸亮度（约5秒一个完整呼吸周期）
	u8 brightness = breath_table[step_count % 50];

	// 计算当前偏移（反转方向：向相反方向移动）
	u8 offset = (RGB_LED_NUM - (step_count % RGB_LED_NUM)) % RGB_LED_NUM;

	// 设置12颗灯珠：6颗紫色(275°) + 6颗黄色(60°)，首尾相连循环移动
	for (i = 0; i < RGB_LED_NUM; i++) {
		u8 r, g, b;
		// 根据偏移计算当前位置属于哪个色块
		u8 pos = (i + offset) % RGB_LED_NUM;
		if (pos < RGB_LED_NUM/2) {
			// 紫色
			hsv_to_rgb(&r, &g, &b, 275, 100, brightness);
		} else {
			// 黄色
			hsv_to_rgb(&r, &g, &b, 60, 100, brightness);
		}
		rgb_colorful_buffer_set(i, r, g, b);
	}

	rgb_value_sync();

	// 延时约100ms
	wlt_ms_delay(10);

	step_count++;
}

//模式27：万圣节
void wlt_hallowmas_mode(void)
{
	u8 i;
	static u16 step = 0;
	static u8 stage = 0;  // 0=第一阶段, 1=第二阶段, 2=第三阶段

	// 检查新指令
	if (scene_reset_flag || LOCAL_MAGIC_MODE == 0 || sg_light_ctrl_data.magicunit != 27) {
		step = 0;
		stage = 0;
		scene_reset_flag = false;
		return;
	}

	if (stage == 0) {
		// 第一阶段：紫色从中间展开，7步
		// step=0: 全黑
		// step=1: 位置5,6为紫色(2颗)
		// step=2: 位置4,5,6,7为紫色(4颗)
		// step=3: 位置3,4,5,6,7,8为紫色(6颗)
		// step=4: 位置2,3,4,5,6,7,8,9为紫色(8颗)
		// step=5: 位置1,2,3,4,5,6,7,8,9,10为紫色(10颗)
		// step=6: 全紫色(12颗)

		for (i = 0; i < RGB_LED_NUM; i++) {
			u8 r, g, b;
			if (step == 0) {
				// 全黑
				hsv_to_rgb(&r, &g, &b, 0, 0, 0);
			} else if (i >= (RGB_LED_NUM/2 - step) && i <= (RGB_LED_NUM/2 + step)) {
				// 从中间展开
				hsv_to_rgb(&r, &g, &b, 275, 100, 100);  // 紫色
			} else {
				hsv_to_rgb(&r, &g, &b, 0, 0, 0);  // 黑色
			}
			rgb_colorful_buffer_set(i, r, g, b);
		}

		if (step >= 18) {
			stage = 1;
			step = 0;
		}

	} else if (stage == 1) {
		// 第二阶段：黄色从两端收合，7步
		// step=0: 保持紫色（稳定1步）
		// step=1: 位置0,11为黄色（左右各1颗）
		// step=2: 位置0,1,10,11为黄色（左右各2颗）
		// step=3: 位置0,1,2,9,10,11为黄色（左右各3颗）
		// step=4: 位置0,1,2,3,8,9,10,11为黄色（左右各4颗）
		// step=5: 位置0,1,2,3,4,7,8,9,10,11为黄色（左右各5颗）
		// step=6: 全黄色

		for (i = 0; i < RGB_LED_NUM; i++) {
			u8 r, g, b;
			if (step == 0) {
				// 保持紫色
				hsv_to_rgb(&r, &g, &b, 275, 100, 100);  // 紫色
			} else if (i < step || i >= (RGB_LED_NUM - step)) {
				// 从两端收合（i<step处理左边，i>=RGB_LED_NUM-step处理右边）
				hsv_to_rgb(&r, &g, &b, 60, 100, 100);  // 黄色
			} else {
				hsv_to_rgb(&r, &g, &b, 275, 100, 100);  // 紫色
			}
			rgb_colorful_buffer_set(i, r, g, b);
		}

		if (step >= 18) {
			stage = 2;
			step = 0;
		}

	} else if (stage == 2) {
		// 第三阶段：黑色从两端收合，7步
		// step=0: 保持黄色（稳定1步）
		// step=1: 位置0,11为黑色（左右各1颗）
		// step=2: 位置0,1,10,11为黑色（左右各2颗）
		// step=3: 位置0,1,2,9,10,11为黑色（左右各3颗）
		// step=4: 位置0,1,2,3,8,9,10,11为黑色（左右各4颗）
		// step=5: 位置0,1,2,3,4,7,8,9,10,11为黑色（左右各5颗）
		// step=6: 全黑色

		for (i = 0; i < RGB_LED_NUM; i++) {
			u8 r, g, b;
			if (step == 0) {
				// 保持黄色
				hsv_to_rgb(&r, &g, &b, 60, 100, 100);  // 黄色
			} else if (i < step || i >= (RGB_LED_NUM - step)) {
				// 从两端收合（i<step处理左边，i>=RGB_LED_NUM-step处理右边）
				hsv_to_rgb(&r, &g, &b, 0, 0, 0);  // 黑色
			} else {
				hsv_to_rgb(&r, &g, &b, 60, 100, 100);  // 黄色
			}
			rgb_colorful_buffer_set(i, r, g, b);
		}

		if (step >= 18) {
			stage = 0;
			step = 0;
		}
	}

	rgb_value_sync();
	wlt_ms_delay(50);  // 每步200ms，每阶段约1.2秒
	step++;
}

//------------------------------------------------------
#define SEG_LEN         6
#define SEG_COUNT       (RGB_LED_NUM / SEG_LEN)


void wlt_110_mode()
{
	static uint8_t shift = 0;

	if(scene_reset_flag)
    {
        shift = 0;
        //清屏
        for(uint8_t y = 0; y < RGB_LED_NUM; y++)
        {
            rgb_colorful_buffer_set(y, 0, 0, 0);
        }
        scene_reset_flag = false;
    }

    //先清空整段buffer
    for(uint8_t y = 0; y < RGB_LED_NUM; y++)
    {
        rgb_colorful_buffer_set(y, 0, 0, 0);
    }

    for(uint8_t s = 0; s < SEG_COUNT; s++)
    {
        uint8_t idx = (s + shift) % 3;
        uint8_t r,g,b;

        if(idx == 0)
        {
            r = 255; g = 0; b = 0;    //红
        }
        else if(idx == 1)
        {
            r = 255; g = 255; b = 255;//白
        }
        else
        {
            r = 0; g = 0; b = 255;    //蓝
        }

        for(uint8_t i = 0; i < SEG_LEN; i++)
        {
            uint8_t pos = s * SEG_LEN + i;
            rgb_colorful_buffer_set(pos, r, g, b);
        }
    }

    shift = (shift + 1) % 3;

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 20 + 1);

}







void iotalink_write_hsv_buffer(void )
{
	u8 r,g,b;
	u8 i=0;
	if(sg_light_ctrl_data.switch_status==0)
	{
		rgb_colorful_buffer_clean(); 
		rgb_value_sync(); //输出数据
		
	}
	else  if(LOCAL_MAGIC_MODE)
	{
		for (i = 0; i<RGB_LED_NUM ; i++)
		{		   
		   hsv_to_rgb( &r , &g , &b , sh[i],ss[i], sv[i]);
		   rgb_colorful_buffer_set(i ,r , g , b); //写入当前点rgb	 
		}

		rgb_value_sync(); //输出数据
	}  
}


#if 0
//颜色擦除
void  wlt_29_mode( void   )
{
	  unsigned int i = 0;
	  unsigned int j = 0;
	
	 for(j= 0 ; j< MAGIC_SCENE_DATA.magicallcnt ; j++)
	  {
	  			//第一个白色
  	 	  index_hsv_Move_Back(0,RGB_LED_NUM,MAGIC_SCENE_DATA.magic_hsv[0].sv,0,100);
		  iotalink_write_hsv_buffer();
		  
		  for(i = 1 ; i<RGB_LED_NUM ; i++)
		  {					 
			 if (LOCAL_MAGIC_MODE==0||sg_light_ctrl_data.magicunit!=29)return;
			  
			  index_hsv_Move_Back(0,RGB_LED_NUM,MAGIC_SCENE_DATA.magic_hsv[j].sh, 100 ,100);
			  iotalink_write_hsv_buffer();
			  			 		 	 
			  wlt_ms_delay(5+magic_rate*0.8);   //35
		  }	
		  wlt_ms_delay(100);   //35
	 }
}
void  wlt_30_mode( void   )
{
	 unsigned int i = 0;

	rgbsingleColor(2,0,128);
	for (i = 1; i<RGB_LED_NUM ; i++)
	{
		if (LOCAL_MAGIC_MODE==0||sg_light_ctrl_data.magicunit !=30)return;
		rgb_colorful_buffer_set(i-1 ,2,0,128); //写入当前点rgb	 
		rgb_colorful_buffer_set(i ,128 ,128  , 128 ); //写入当前点rgb	 
		wlt_ms_delay(5+magic_rate*0.8);   //35

		rgb_value_sync(); //输出数据
	}


	  

}

void wlt_33_mode()
{
	int i;
	static j=0;
	
	static u16 sh[] = {0,30,60,90,120,150,180,210,240,270,300,330,360};
	int sv;
	for (i=0;i<RGB_LED_NUM*2;i++)
	{

		if (LOCAL_MAGIC_MODE==0||sg_light_ctrl_data.magicunit !=33)return;
		sv = 100-10*i;
		if(sv<=0)sv=0;

		hsv_to_rgb(&sr[i], &sg[i], &sb[i], sh[j], 100, sv);
		index_colorful_buffer_Move_Back(0,RGB_LED_NUM,sr[i],	sg[i], sb[i]);
		
		wlt_ms_delay(magic_rate*0.5+10);
  		rgb_value_sync();// 

   }

	j++;
	if(j==12) {j=0;}
	rgb_value_sync();// 

}

#endif


//时光机1 - 红黄灯珠带着白条移动，直到全部变白
void wlt_timemachine1_mode(void)
{
    static u8 phase = 0;              // 0=红，1=黄
    static u8 head_pos = 0;           // 车头起始位置
    static u8 wave_dir = 0;           // 0:火车白波前进  1:黑波前进
    static bool completed = false;
    
    // 检查新指令，初始化
    if (scene_reset_flag || LOCAL_MAGIC_MODE == 0 || (sg_light_ctrl_data.magicunit != 29 && sg_light_ctrl_data.magicunit != 150)) {
        phase = 0;
        head_pos = 0;
        wave_dir = 0;
        completed = false;
        scene_reset_flag = false;
		return;
    }

    if(wave_dir == 0)
    {
        // ========== 火车白波阶段：每帧前进一格，3个连续车头 ==========
        if(head_pos < RGB_LED_NUM)
        {
            head_pos++;
        }
        // 全部走完，切黑波
        if(head_pos >= RGB_LED_NUM)
        {
            head_pos = RGB_LED_NUM;
            wave_dir = 1;
            return;
        }

        // 渲染
        for (uint8_t i = 0; i < RGB_LED_NUM; i++)
        {
            u8 r, g, b;
            if(i < head_pos - 3)
            {
                // 车头后面：白色
                r = 255; g = 255; b = 255;
            }
            else if(i >= (head_pos - 3) && i < head_pos)
            {
                // 连续3个车头
                if (phase == 0) {
                    r = 255; g = 0; b = 0;    //红
                } else {
                    r = 255; g = 255; b = 0;  //黄
                }
            }
            else
            {
                r = 0; g = 0; b = 0;
            }
            rgb_colorful_buffer_set(i, r, g, b);
        }
        // 红黄交替，每帧翻转车头颜色
        phase = !phase;
    }
    else
    {
        // ========== 黑波阶段：黑点逐点往前走 ==========
        static u8 black_pos = 0;
        if(black_pos < RGB_LED_NUM)
        {
            black_pos++;
        }
        // 全黑，重置火车，重新发车
        if(black_pos >= RGB_LED_NUM)
        {
            black_pos = 0;
            head_pos = 0;
            wave_dir = 0;
            phase = 0;
            return;
        }

        for (uint8_t i = 0; i < RGB_LED_NUM; i++)
        {
            if(i < black_pos)
            {
                rgb_colorful_buffer_set(i, 0, 0, 0);
            }
            else
            {
                rgb_colorful_buffer_set(i, 255, 255, 255);
            }
        }
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 10 + 2);
}



//时光机2 - 白条从左到右移动，直到全部变白
void wlt_timemachine2_mode(void)
{
    static u8 white_count = 0;       // 白色灯珠的数量
    static u8 black_count = 0;       // 黑色灯珠的数量
    static u8 dir = 0;               // 0:白波前进  1:黑波前进
    
    // 检查新指令，初始化
    if (scene_reset_flag || LOCAL_MAGIC_MODE == 0 || (sg_light_ctrl_data.magicunit != 30 && sg_light_ctrl_data.magicunit != 152)) {
        white_count = 0;
        black_count = 0;
        dir = 0;
        scene_reset_flag = false;
        return;
    }
    
    // 白波阶段：白点逐点往右推进
    if (dir == 0)
    {
        if (white_count < RGB_LED_NUM)
        {
            white_count++;
        }

        // 全部变白后，切换为黑波阶段
        if (white_count >= RGB_LED_NUM)
        {
            white_count = RGB_LED_NUM;
            black_count = 0;
            dir = 1;
        }

        // 渲染：左边连续白色，右边黑色
        for (uint8_t i = 0; i < RGB_LED_NUM; i++)
        {
            if (i < white_count)
            {
                rgb_colorful_buffer_set(i, 255, 255, 255);
            }
            else
            {
                rgb_colorful_buffer_set(i, 0, 0, 0);
            }
        }
    }
    // 黑波阶段：黑点逐点往右推进
    else
    {
        if (black_count < RGB_LED_NUM)
        {
            black_count++;
        }

        // 全部变黑后，切换回白波阶段
        if (black_count >= RGB_LED_NUM)
        {
            black_count = RGB_LED_NUM;
            white_count = 0;
            dir = 0;
        }

        // 渲染：左边连续黑色，右边白色
        for (uint8_t i = 0; i < RGB_LED_NUM; i++)
        {
            if (i < black_count)
            {
                rgb_colorful_buffer_set(i, 0, 0, 0);
            }
            else
            {
                rgb_colorful_buffer_set(i, 255, 255, 255);
            }
        }
    }

    rgb_value_sync();
    wlt_ms_delay(magic_rate / 10 + 2);
}



//流星1 - 模拟单个流星从左到右划过LED灯带的效果
void wlt_meteor1_mode(void)
{
    uint8_t i;
    static u8 meteor_pos = 0;         // 流星当前位置
    static u8 tail_length = 8;        // 流星尾巴长度
    static u8 meteor_brightness = 100;// 流星头部亮度
    static u8 speed = 1;              // 流星移动速度
    static u8 speed_counter = 0;      // 速度计数器，控制移动频率

    // 增加速度计数器
    speed_counter++;
    if (speed_counter < speed) {
        // 还未达到移动条件，保持当前状态
        // 直接同步输出当前颜色
        rgb_value_sync();
        wlt_ms_delay(1);
        return;
    }
    speed_counter = 0;

    // 清除所有灯珠颜色
    for (i = 0; i < RGB_LED_NUM; i++) {
        rgb_colorful_buffer_set(i, 0, 0, 0);
    }

    // 绘制流星（白色）
    for (i = 0; i < tail_length; i++) {
        if (meteor_pos - i >= 0 && meteor_pos - i < RGB_LED_NUM) {
            u8 r, g, b;
            // 计算当前位置的亮度，从头部到尾部逐渐变暗
            u8 brightness = meteor_brightness - (i * meteor_brightness / tail_length);
            if (brightness < 5) brightness = 5; // 确保尾部有最低亮度

            // 将HSV转换为RGB（白色：色相任意，饱和度0，亮度brightness）
            hsv_to_rgb(&r, &g, &b, 0, 0, brightness);

            // 设置流星当前位置的颜色
            rgb_colorful_buffer_set(meteor_pos - i, r, g, b);
        }
    }

    // 更新流星位置
    meteor_pos++;
    if (meteor_pos >= RGB_LED_NUM + tail_length) {
        // 流星已经划过整个灯带，重新开始
        meteor_pos = 0;
        // 随机调整尾巴长度（6-12个灯珠）
        tail_length = 6 + (rand() % 7);
    }

    // 将颜色数据同步输出到LED灯带
    rgb_value_sync();

    // 添加适当的延迟，控制动画速度
    wlt_ms_delay(1);
}



//流星2 - 模拟单个流星从右到左划过LED灯带的效果
void wlt_meteor2_mode(void)
{
    int i;
    static signed char meteor_pos = 11; // 流星当前位置（从右往左，初始在位置11）
    static u8 tail_length = 8;       // 流星尾巴长度
    static u8 meteor_brightness = 100;// 流星头部亮度
    static u8 speed = 1;             // 流星移动速度
    static u8 speed_counter = 0;    // 速度计数器，控制移动频率
    static u8 initialized = 0;      // 初始化标志

    // 首次调用时初始化位置
    if (!initialized) {
        meteor_pos = RGB_LED_NUM - 1;  // 从最右边开始
        tail_length = 6 + (rand() % 7);
        initialized = 1;
    }

    // 增加速度计数器
    speed_counter++;
    if (speed_counter < speed) {
        // 还未达到移动条件，保持当前状态
        rgb_value_sync();
        wlt_ms_delay(1);
        return;
    }
    speed_counter = 0;

    // 清除所有灯珠颜色
    for (i = 0; i < RGB_LED_NUM; i++) {
        rgb_colorful_buffer_set(i, 0, 0, 0);
    }

    // 绘制流星（白色，从右到左）
    for (i = 0; i < tail_length; i++) {
        if (meteor_pos + i >= 0 && meteor_pos + i < RGB_LED_NUM) {
            u8 r, g, b;
            // 计算当前位置的亮度，从头部到尾部逐渐变暗
            u8 brightness = meteor_brightness - (i * meteor_brightness / tail_length);
            if (brightness < 5) brightness = 5; // 确保尾部有最低亮度

            // 将HSV转换为RGB（白色：饱和度0，亮度brightness）
            hsv_to_rgb(&r, &g, &b, 0, 0, brightness);

            // 设置流星当前位置的颜色（meteor_pos + i 向左移动）
            rgb_colorful_buffer_set(meteor_pos + i, r, g, b);
        }
    }

    // 更新流星位置（从右往左移动）
    if (meteor_pos <= -tail_length) {
        // 流星完全离开灯带，重新从右边出现
        meteor_pos = RGB_LED_NUM - 1;
        tail_length = 6 + (rand() % 7);
        speed_counter = 0;  // 重置计数器，立即开始移动
    }
    meteor_pos--;

    // 将颜色数据同步输出到LED灯带
    rgb_value_sync();

    // 添加适当的延迟，控制动画速度
    wlt_ms_delay(1);
}


//烟花秀 - 模拟流星划过LED灯带的效果（7彩色+白色）
void wlt_fireworkshow_mode(void)
{
    int i;
    static u8 meteor_pos = 0;         // 流星当前位置
    static u8 tail_length = 8;        // 流星尾巴长度
    static u8 meteor_brightness = 100;// 流星头部亮度
    static u8 speed = 1;              // 流星移动速度
    static u8 speed_counter = 0;      // 速度计数器，控制移动频率
    static u8 current_hue = 0;         // 当前流星颜色（色相）
    static bool initialized = false;   // 初始化标志

    // 首次调用时初始化随机颜色
    if (!initialized) {
        // 8种颜色：7彩虹色(H=0,30,60,120,180,240,270) + 白色(S=0)
        // 随机选择一种颜色
        u8 color_idx = rand() % 8;
        if (color_idx < 7) {
            // 7彩虹色：红、橙、黄、绿、青、蓝、紫
            current_hue = color_idx * 40;  // 0, 40, 80, 120, 160, 200, 240
        } else {
            // 白色：使用特殊标记值255，在绘制时单独处理
            current_hue = 255;
        }
        initialized = true;
    }

    // 增加速度计数器
    speed_counter++;
    if (speed_counter < speed) {
        // 还未达到移动条件，保持当前状态
        // 直接同步输出当前颜色
        rgb_value_sync();
        wlt_ms_delay(1);
        return;
    }
    speed_counter = 0;

    // 清除所有灯珠颜色
    for (i = 0; i < RGB_LED_NUM; i++) {
        rgb_colorful_buffer_set(i, 0, 0, 0);
    }

    // 绘制流星（7彩色+白色）
    for (i = 0; i < tail_length; i++) {
        if (meteor_pos - i >= 0 && meteor_pos - i < RGB_LED_NUM) {
            u8 r, g, b;
            // 计算当前位置的亮度，从头部到尾部逐渐变暗
            u8 brightness = meteor_brightness - (i * meteor_brightness / tail_length);
            if (brightness < 5) brightness = 5; // 确保尾部有最低亮度

            // 将HSV转换为RGB
            if (current_hue == 255) {
                // 白色：色相任意，饱和度0
                hsv_to_rgb(&r, &g, &b, 0, 0, brightness);
            } else {
                // 7彩色：饱和度100
                hsv_to_rgb(&r, &g, &b, current_hue, 100, brightness);
            }

            // 设置流星当前位置的颜色
            rgb_colorful_buffer_set(meteor_pos - i, r, g, b);
        }
    }

    // 更新流星位置
    meteor_pos += 3;
    if (meteor_pos >= RGB_LED_NUM + tail_length) {
        // 流星已经划过整个灯带，重新开始
        meteor_pos = 0;
        // 随机调整尾巴长度（6-12个灯珠）
        tail_length = 6 + (rand() % 7);
        // 随机选择新颜色
        u8 color_idx = rand() % 8;
        if (color_idx < 7) {
            current_hue = color_idx * 40;
        } else {
            current_hue = 255;
        }
    }

    // 将颜色数据同步输出到LED灯带
    rgb_value_sync();

    // 添加适当的延迟，控制动画速度
    wlt_ms_delay(1);
}


//------------------------------------------------------------------------------------------------//


// 幻彩流动效果（支持正反向切换）
void haoyida_magic_flow_effect( int mode)
{
    static u16 start_hue = 0;  // 起始色相（彩虹色偏移）
    u16 led_idx = 0;
    u8 r, g, b;
	static bool flow_direction = 0; // 0=正向流动（默认），1=反向流动	
	flow_direction = mode%2;

    // 1. 清空颜色缓存
    rgb_colorful_buffer_clean();

    // 2. 生成流动光带（彩虹色+亮度渐变）
    for (led_idx = 0; led_idx < RGB_LED_NUM ; led_idx++)
    {
        // 色相渐变（每灯珠偏移10°，反向时色相递减）
        u16 current_hue = flow_direction ? 
                          (start_hue - led_idx * 5 + 360) % 360 :  // 反向：色相递减（+360避免负数）
                          (start_hue + led_idx * 5) % 360;         // 正向：色相递增
        
        // 光带亮度渐变（正反通用）
        u8 current_bright =  100*(1 - (led_idx / (float)RGB_LED_NUM) * 0.7); 
        
        // HSV转RGB（复用原代码工具函数）
        hsv_to_rgb(&r, &g, &b, current_hue, 100, current_bright);
        
        // 计算当前灯珠位置（循环流动，反向时位置递减）
        u16 pos = flow_direction ? 
                  (RGB_LED_NUM + (start_hue / 5 - led_idx)) % RGB_LED_NUM :  // 反向：位置递减
                  (start_hue / 5 + led_idx) % RGB_LED_NUM;                   // 正向：位置递增
        
        // 写入颜色缓存
        rgb_colorful_buffer_set(pos, r, g, b);
    }

    // 3. 刷新灯带显示
    rgb_value_sync();

    // 4. 更新起始色相（控制流动方向和速度）
    if (flow_direction)
    {
        // 反向：色相递减（+360避免负数）
        start_hue = (start_hue + 10) % 360;
    }
    else
    {
        // 正向：色相递增
		start_hue = (start_hue - 10 + 360) % 360;
    }

    // 5. 速度延时（复用原代码延时函数）
    wlt_ms_delay(magic_rate);
}

// 明暗过渡
void haoyida_shade_light_transition(bool dir)
{

	// 亮度曲线按 36 颗灯珠补齐(原 30 项导致后 6 点越界读取随机内存)
	static u8 sv[] = {0,3,4,5,6,10,12,15,20,25,30,32,38,40,45,48,50,48,
					  45,40,38,32,30,25,20,15,12,10,6,5,4,3,2,1,0,0};

//	static u8 sv[] = {0,8,20,50,20,8,0,8,20,50,20,8,0};//亮度直接流动
	static int i ,j,  K ;//颜色

//流动下一个再变
    if(dir)	
    {

		
		index_hsv_Move_Back(0,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_hsv[j].sh,0,0);
		for(int w=0;w<5;w++)//变5次再动
		{
			Array_Color_Move_Back(0,sizeof(sv),sv);
			for (i=0;i<RGB_LED_NUM;i++)
			{
				hsv_to_rgb(&r, &g, &b, sh[i] , 100, sv[i]*2);
				rgb_colorful_buffer_set(i ,r ,g  , b ); //写入当前点rgb	 
			}
			rgb_value_sync();// 

			wlt_ms_delay(105 - sg_light_ctrl_data.speed);//速度联动APP/BLE下发(0-100),越大越快
		}
	}
    else 	
    {
		
		
		index_hsv_Move_Pre(0,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_hsv[j].sh,0,0);

		for(int w=0;w<5;w++)//
		{

			Array_Color_Move_Pre(0,sizeof(sv),sv);
			for (i=0;i<RGB_LED_NUM;i++)
			{
				hsv_to_rgb(&r, &g, &b, sh[i] , 100, sv[i]*2);
				rgb_colorful_buffer_set(i ,r ,g  , b ); //写入当前点rgb	 
			}
			rgb_value_sync();// 

			wlt_ms_delay(105 - sg_light_ctrl_data.speed);//速度联动APP/BLE下发(0-100),越大越快
		}
	}

	K++;
	if(K==RGB_LED_NUM/2)//一半颜色块
	{
		K=0;
		j++;	
		if(j>=MAGIC_SCENE_DATA.magicallcnt) j=0;
	}

}
// 明暗过渡x色 9-22
// 明暗过渡x色 9-22: 每6点同色色块流动, 六色推过后目标色推满替换
void haoyida_shade_light_transition_xse( int mode)
{
	static u8 xse_step = 0;        // 0-5: 六色色块依次推入; 6-11: 目标色推满
	static u8 xse_last_mode = 0;
	const u8 flow_rgb[6][3] = {
		{255,  0,  0},  // 红
		{255,127,  0},  // 橙
		{255,255,  0},  // 黄
		{  0,255,  0},  // 绿
		{  0,255,255},  // 青
		{255,  0,255}   // 紫
	};
	hsv_h_t sh[]={0,120,240,180,60,300,377};
	u8 rr, gg, bb;
	int n;

	if (sg_light_ctrl_data.custome_unit != mode)
	{
		return;
	}
	/* 场景切换时重置进度 */
	if (xse_last_mode != mode)
	{
		xse_last_mode = mode;
		xse_step = 0;
	}

	/* 目标色: case9-20 按场景取色相, case21-22 白色 */
	if(mode<21)
		hsv_to_rgb(&r, &g, &b, sh[(mode-9)/2] , 100, 100);
	else
		hsv_to_rgb(&r, &g, &b, 0 , 0, 100);

	/* 前6步推六彩色, 后6步推目标色 */
	if (xse_step < 6)
	{
		rr = flow_rgb[xse_step][0];
		gg = flow_rgb[xse_step][1];
		bb = flow_rgb[xse_step][2];
	}
	else
	{
		rr = r;
		gg = g;
		bb = b;
	}

	/* 一次推入 6 颗同色色块, 再平滑过渡显示 */
	for (n = 0; n < 6; n++)
	{
		if (mode%2)
			index_rgb_Move_Back(0, RGB_LED_NUM, rr, gg, bb);
		else
			index_rgb_Move_Pre(0, RGB_LED_NUM, rr, gg, bb);
	}
	iotalink_rgb_relax_2(20);

	xse_step++;
	if (xse_step >= 12) xse_step = 0;
}

// 拖尾 23-38
void haoyida_tuowei_transition( int mode)
{

//	static u8 sv[] = {0,8,20,50,20,8,0,8,20,50,20,8,0};//亮度直接流动
	static int i ;//颜色
	int ss =100;//颜色
	if(mode==37||mode == 38 ) ss= 0;//白色

	mode_k++;
	if(mode_k>=RGB_LED_NUM)//整圈换色
////	if(sv[0]==0)
	{
		mode_k=0;
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
	}



//流动下一个再变
    if(mode%2)	
    {
		// 亮度曲线按 36 颗灯珠补齐(原 30 项导致后 6 点越界)
		static u8 sv[] = {0,1,2,3,5,8,10,12,15,20,25,30,30,32,35,38,40,45,
						  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

		
		index_hsv_Move_Back(0,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_hsv[mode_i].sh,0,0);
		for(int w=0;w<5;w++)//变5次再动
		{
			Array_Color_Move_Back(0,sizeof(sv),sv);
			for (i=0;i<RGB_LED_NUM;i++)
			{
				hsv_to_rgb(&r, &g, &b, sh[i] , ss, sv[i]*20/9);
				rgb_colorful_buffer_set(i ,r ,g  , b ); //写入当前点rgb	 
			}
			rgb_value_sync();// 

			wlt_ms_delay((330 - sg_light_ctrl_data.speed*2)/5);
		}
	}
    else 	
    {
			// 亮度曲线按 36 颗灯珠补齐(原 30 项导致后 6 点越界)
		static u8 sv[] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
						  45,40,38,35,32,30,30,25,20,15,12,10,8,5,3,2,1,0};
		
		index_hsv_Move_Pre(0,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_hsv[mode_i].sh,0,0);

		for(int w=0;w<5;w++)//
		{

			Array_Color_Move_Pre(0,sizeof(sv),sv);
			for (i=0;i<RGB_LED_NUM;i++)
			{
				hsv_to_rgb(&r, &g, &b, sh[i] , ss, sv[i]*20/9);
				rgb_colorful_buffer_set(i ,r ,g  , b ); //写入当前点rgb	 
			}
			rgb_value_sync();// 

			wlt_ms_delay((330 - sg_light_ctrl_data.speed*2)/5);
		}
	}

}

// // 39-56
void haoyida_liushui( int mode)
{

	mode_k++;
	if(mode_k>RGB_LED_NUM/2)//一半颜色块
	{
		mode_k=0;
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
	}

    if(mode%2)		
    {
    	index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate*0.5+50);
		rgb_value_sync(); //输出数据	
    }
	else
	{
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate*0.5+50);
		rgb_value_sync(); //输出数据	
	}

}

//------------------------------------------------------------------------------------------------//
#if 1

// 闭幕/拉幕效果核心函数 57-76
void haoyida_curtain_effect( int mode)
{
    u16 mid_led = RGB_LED_NUM / 2; // 灯带中点
	mode_k++;
	if(mode_k>RGB_LED_NUM/2)//一半颜色块
	{
		mode_k=0;
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
	}

    if(mode%2)		
    {

		if(MAGIC_SCENE_DATA.magicallcnt==1)
		{

		
			index_colorful_buffer_Move_Back(0, mid_led,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);		
			index_colorful_buffer_Move_Pre(mid_led,RGB_LED_NUM ,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);


		    rgb_value_sync();
			wlt_ms_delay(magic_rate/5+20);

			index_colorful_buffer_Move_Back(0, mid_led,0,0,0);
			index_colorful_buffer_Move_Pre(mid_led,RGB_LED_NUM,0,0,0);

		}
		else
		{
			
	    	index_colorful_buffer_Move_Back(0, mid_led,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			index_colorful_buffer_Move_Pre(mid_led,RGB_LED_NUM ,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);

		}

		
    }
	else
	{
		if(MAGIC_SCENE_DATA.magicallcnt==1)
		{
			index_colorful_buffer_Move_Pre(0, mid_led,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			index_colorful_buffer_Move_Back(mid_led, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			    // 4. 刷新灯带显示
		    rgb_value_sync();
			wlt_ms_delay(magic_rate/5+20);

			index_colorful_buffer_Move_Pre(0, mid_led,0,0,0);
			index_colorful_buffer_Move_Back(mid_led,RGB_LED_NUM,0,0,0);

		}
		else
		{

			index_colorful_buffer_Move_Pre(0, mid_led,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			index_colorful_buffer_Move_Back(mid_led, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);

		}
	
	}

		// 4. 刷新灯带显示
	rgb_value_sync();
	wlt_ms_delay(magic_rate/5+20);



}
//77-82 追光
void haoyida_Following_light( int mode)
{

	mode_k++;
	if(mode_k>RGB_LED_NUM)//
	{
		mode_k=0;
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
	}
    if(mode%2)		
    {
    	index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
    }
	else
	{
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
	}


}
// 83-88 飘动
void haoyida_83_88_effect( int mode)
{
	

	mode_i++;	
	if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
	

	if(mode%2)		
    {
    	index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate+20);
		rgb_value_sync(); //输出数据	
    }
	else
	{
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate+20);
		rgb_value_sync(); //输出数据	
	}

}
// 89-112 跑动
void haoyida_89_112_effect( int mode)
{
	
	mode_k++;
	if(mode_k>RGB_LED_NUM/2)//
	{
		mode_k=0;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
	}
	
    if(mode%2)		
    {
    

		
		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Back(RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Back(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
		for(int i =0;i<RGB_LED_NUM/2-3 ;i++)//
		{

			
			index_colorful_buffer_Move_Back(0, RGB_LED_NUM/2,0,0,0);
			index_colorful_buffer_Move_Back( RGB_LED_NUM/2, RGB_LED_NUM,0,0,0);

			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据	
		}
	
    }
	else
	{
		
		
		

		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Pre(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;

		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Pre(RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);

		
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
		for(int i =0;i<RGB_LED_NUM/2-3 ;i++)//
		{
		
			
			index_colorful_buffer_Move_Pre(0, RGB_LED_NUM/2,0,0,0);
			index_colorful_buffer_Move_Pre( RGB_LED_NUM/2, RGB_LED_NUM,0,0,0);
		
			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据	
		}


	}
}
// 113_142 带底色跑动
void haoyida_113_142_effect( int mode)
{
	mode_k++;
	if(mode_k>RGB_LED_NUM/2)//
	{
		mode_k=0;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=1;
	}
	
    if(mode%2)		
    {
    

		
		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Back(RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=1;
		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Back(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate/5+20);//修复插点后停顿155ms:与推动帧一致
		rgb_value_sync(); //输出数据	
	
		for(int i =0;i<RGB_LED_NUM/2-3 ;i++)//
		{

			index_colorful_buffer_Move_Back(0, RGB_LED_NUM/2, MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			index_colorful_buffer_Move_Back(RGB_LED_NUM/2,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);


			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据	
		}
	
    }
	else
	{
		

		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Pre(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		mode_i++;	
		if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=1;

		for(int n=0;n<3;n++)//3点同色
			index_colorful_buffer_Move_Pre(RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);

		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
		for(int i =0;i<RGB_LED_NUM/2-3 ; i++)//
		{
		
			index_colorful_buffer_Move_Pre(0, RGB_LED_NUM/2, MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			index_colorful_buffer_Move_Pre(RGB_LED_NUM/2,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
		
			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据	
		}


	}	

}
// YXXY流动
void haoyida_143_166_effect( int mode)
{
	if(mode%2)		 
	{

		Move_Back();
	}
	else 
		Move_Pre();


	rgb_value_sync(); 
	wlt_ms_delay(magic_rate/5+20);


}
//  
void haoyida_167_180_effect( int mode)
{
	if(mode%2)		 
	{
		Move_Back();
	}
	else 
		Move_Pre();
	
	rgb_value_sync(); 
	wlt_ms_delay(magic_rate/5+20);

}


void haoyida_181_186_effect( int mode)
{
	int mode_i_2;
	

	if(mode%2)		
    {
		mode_i_2 = mode_i-1;

		if(mode_i_2<0) mode_i_2= MAGIC_SCENE_DATA.magicallcnt-1;

		index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].r,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].g,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].b);
			wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
    	index_colorful_buffer_Move_Back(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	

	
		mode_k++;
		if(mode_k>RGB_LED_NUM/2)	//刷完2色 下一色
		{
			mode_k=0;
			mode_i++;
			
			if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
			rgbsingleColor(MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据			
		}	
	}
	else
	{
		mode_i_2 = mode_i-1;
		
		if(mode_i_2<0) mode_i_2= MAGIC_SCENE_DATA.magicallcnt-1;
		
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].r,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].g,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].b);
			wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
		
		mode_k++;
		if(mode_k>RGB_LED_NUM/2)	//刷完2色 下一色
		{
			mode_k=0;
			mode_i++;
			if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
			rgbsingleColor(MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据			
		}


	}





}

void haoyida_187_192_effect( int mode)
{
	int mode_i_2;
	
	if(mode%2)		
    {
		mode_i_2 = mode_i-1;
		if(mode_i_2<0) mode_i_2= MAGIC_SCENE_DATA.magicallcnt-1;

		index_colorful_buffer_Move_Back(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].r,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].g,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].b);
		index_colorful_buffer_Move_Pre( RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].r,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].g,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].b);
			wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
    	index_colorful_buffer_Move_Back(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Pre( RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);

		
		wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	

	
		mode_k++;
		if(mode_k>RGB_LED_NUM/4)	//刷完2色 下一色
		{
			mode_k=0;
			mode_i++;
			
			if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
			rgbsingleColor(MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据			
		}	
	}
	else
	{
		mode_i_2 = mode_i-1;
		
		if(mode_i_2<0) mode_i_2= MAGIC_SCENE_DATA.magicallcnt-1;
		
		index_colorful_buffer_Move_Pre(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].r,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].g,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].b);
		index_colorful_buffer_Move_Back( RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].r,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].g,MAGIC_SCENE_DATA.magic_rgb[mode_i_2].b);
			wlt_ms_delay(magic_rate/5+20);
		rgb_value_sync(); //输出数据	
		
    	index_colorful_buffer_Move_Pre(0, RGB_LED_NUM/2,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
		index_colorful_buffer_Move_Back( RGB_LED_NUM/2, RGB_LED_NUM,MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);

		mode_k++;
		if(mode_k>RGB_LED_NUM/4)	//刷完2色 下一色
		{
			mode_k=0;
			mode_i++;
			if(mode_i>=MAGIC_SCENE_DATA.magicallcnt) mode_i=0;
			rgbsingleColor(MAGIC_SCENE_DATA.magic_rgb[mode_i].r,MAGIC_SCENE_DATA.magic_rgb[mode_i].g,MAGIC_SCENE_DATA.magic_rgb[mode_i].b);
			wlt_ms_delay(magic_rate/5+20);
			rgb_value_sync(); //输出数据			
		}
	}

}
// 明暗过渡流水
void  haoyida_214_220_effect(void)
{
	u8 step=10;
	static	s32 gain_red,gain_green,gain_blue ;
	static s32 diffRed ,diffGreen,diffBlue;
	static u8 magicunit_bak = 0;

	// 亮度曲线按 36 颗灯珠补齐(原 19 项导致后 17 点越界)
	static u8 sv[] = {0,3,6,12,20,35,50,35,20,12,6,3,
					  0,3,6,12,20,35,50,35,20,12,6,3,
					  0,3,6,12,20,35,50,35,20,12,6,3};
	static int i ,j, k ;//颜色

	Array_Color_Move_Back(0,sizeof(sv),sv);
	for (i=0;i<RGB_LED_NUM;i++)
	{
		hsv_to_rgb(&sr[i], &sg[i], &sb[i], MAGIC_SCENE_DATA.magic_hsv[0].sh , 100, sv[i]/2);
		//rgb_colorful_buffer_set(i ,r ,g  , b ); //写入当前点rgb	
	}
	for (i=1;i<step;i++)
	{
		if (magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
		{
			 magicunit_bak = sg_light_ctrl_data.custome_unit; 
			return ;
		}	 
		 for (k=0;k<RGB_LED_NUM;k++)
		 {
				//实际rgb差值
				 diffRed   = sr[k] - sr_bk[k];
				 diffGreen = sg[k] - sg_bk[k];
				 diffBlue  = sb[k] - sb_bk[k];	
				 
				 //步长
				 gain_red=diffRed/step;
				 gain_green=diffGreen/step;
				 gain_blue=diffBlue/step; 
				 
				 //目标数值  
				 rgb_colorful_values[k][0]=sr_bk[k]+gain_red*i; 				 
				 rgb_colorful_values[k][1]=sg_bk[k]+gain_green*i;
				 rgb_colorful_values[k][2]=sb_bk[k]+gain_blue*i;
				 //关灯
				 if((LOCAL_MAGIC_MODE==false))
				 {
						 k=RGB_LED_NUM;
						 return ;
				 }	
		 }//magic_rate/10+20
		 wlt_ms_delay(2);
		 rgb_value_sync(); //输出数据 
	}	
	memcpy(sr_bk,sr,sizeof(sr));
	memcpy(sg_bk,sg,sizeof(sg));
	memcpy(sb_bk,sb,sizeof(sb));
	
	wlt_ms_delay(magic_rate*0.1);

}

void haoyida_221_228_effect(void)
{
		unsigned int i = 0, j = 0;
	static int magicunit_bak;

	static unsigned char num = 6;      // 从中间1个点开始扩散
	static unsigned char color_i = 0;      // 从中间1个点开始扩散
	u8 interval = RGB_LED_NUM / 2;     // 中间位置
	unsigned char r, g, b;

	//hsv_to_rgb(&r, &g, &b, sh1, ss, sv);

	// 从中间向两端扩散 i 代表扩散层数
	for (i = 0; i < num; i++)
	{
		// 点亮：中间 ±i 位置
		for (j = 0; j < 2; j++)
		{
			int pos;
			if (j == 0)
				pos = interval - 1 - i;    // 左侧(双中心 17/18, i=17 时到点0)
			else
				pos = interval + i;        // 右侧(i=17 时到点35)

			// 边界保护，防止越界
			if (pos >= 0 && pos < RGB_LED_NUM)
				rgb_colorful_buffer_set(pos, MAGIC_SCENE_DATA.magic_rgb[color_i].r,MAGIC_SCENE_DATA.magic_rgb[color_i].g,MAGIC_SCENE_DATA.magic_rgb[color_i].b);
		}
		
		rgb_value_sync();
		wlt_ms_delay(magic_rate*2+10);
		
		//if ( magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
		if ( magicunit_bak != sg_light_ctrl_data.custome_unit||LOCAL_MAGIC_MODE==0)
		{
			magicunit_bak = sg_light_ctrl_data.custome_unit;
			color_i = 0;
			num = 1; 
			return;
		}

		// 灭灯（移动效果用）
		if (i < num-1)
		{
			for (j = 0; j < 2; j++)
			{
				int pos;
				if (j == 0)
					pos = interval - 1 - i;    // 左侧(双中心 17/18)
				else
					pos = interval + i;

				if (pos >= 0 && pos < RGB_LED_NUM)
					rgb_colorful_buffer_set(pos, 0, 0, 0);
			}
		}
		//增加闪烁感 
		//rgb_value_sync();
		//wlt_ms_delay(magic_rate*2+10);
	}

	num--;  // 扩散层数递减
	// 一轮扩散完成，切换颜色
	if (num == 0)
	{
		num = interval;  // 最大扩散到两端
		color_i++;
		if(color_i>=MAGIC_SCENE_DATA.magicallcnt) color_i=0;
		rgb_colorful_buffer_clean();
	}

	// 保持当前扩散终点常亮
	for (j = 0; j < 2; j++)
	{
		int pos;
		if (j == 0)
			pos = interval - 1 - num;    // 左侧当前终点(双中心 17/18)
		else
			pos = interval + num;        // 右侧当前终点

		if (pos >= 0 && pos < RGB_LED_NUM)
			rgb_colorful_buffer_set(pos, MAGIC_SCENE_DATA.magic_rgb[color_i].r,MAGIC_SCENE_DATA.magic_rgb[color_i].g,MAGIC_SCENE_DATA.magic_rgb[color_i].b);
	}

	rgb_value_sync();
	wlt_ms_delay(magic_rate*2+10);
}

//------------------------------------------------------------------------------------------------//

void haoyida_234_mode_deal( int modeunite)
{

	switch (modeunite)
	{
		case 0://自动循环
			break;
		case 1://正向幻彩	
			haoyida_magic_flow_effect(modeunite%2);	
			break;	
		case 2://反向幻彩
			haoyida_magic_flow_effect(modeunite%2);
			break;

		case 3://正向七色明暗过渡
		case 4://反向七色明暗过渡
		case 5://正向红绿蓝明暗过渡
		case 6://反向红绿蓝明暗过渡
		case 7://正向黄青紫明暗过渡
		case 8://反向黄青紫明暗过渡
			haoyida_shade_light_transition(modeunite%2);
			break;

		case 9: //正向六色明暗过渡红色
		case 11://正向六色明暗过渡绿色
		case 13://正向六色明暗过渡蓝色
		case 15://正向六色明暗过渡青色
		case 17://正向六色明暗过渡黄色
		case 19://正向六色明暗过渡紫色
		case 21://正向六色明暗过渡白色
		case 10://反向六色明暗过渡红色
		case 12://反向六色明暗过渡绿色
		case 14://反向六色明暗过渡蓝色
		case 16://反向六色明暗过渡青色
		case 18://反向六色明暗过渡黄色
		case 20://反向六色明暗过渡紫色
		case 22://反向六色明暗过渡白色
			haoyida_shade_light_transition_xse(modeunite);
			break;
		case 23://正向七彩拖尾
		case 24://反向七彩拖尾			
		case 25://正向红色拖尾			
		case 26://反向红色拖尾		
		case 27://正向绿色拖尾			
		case 28://反向绿色拖尾			
		case 29://正向蓝色拖尾			
		case 30://反向蓝色拖尾			
		case 31://正向黄色拖尾			
		case 32://反向黄色拖尾		
		case 33://正向青色拖尾			
		case 34://反向青色拖尾		
		case 35://正向紫色拖尾	
		case 36://反向紫色拖尾	
		case 37://正向白色拖尾
		case 38://反向白色拖尾
			haoyida_tuowei_transition(modeunite);	
			break;
		case 39://正向七彩流水
		case 40://反向七彩流水
		case 41://正向红绿蓝流水
		case 42://反向红绿蓝流水
		case 43://正向黄青紫流水
		case 44://反向黄青紫流水
		case 45://正向红绿流水
		case 46://反向红绿流水
		case 47://正向绿蓝流水
		case 48://反向绿蓝流水
		case 49://正向黄蓝流水
		case 50://反向黄蓝流水
		case 51://正向黄青流水
		case 52://反向黄青流水
		case 53://正向青紫流水
		case 54://反向青紫流水
		case 55://正向黑白流水
		case 56://反向黑白流水
			 haoyida_liushui(modeunite);
			break;
		case 57://七彩闭幕
		case 58://七彩拉幕
		case 59://红绿蓝闭幕
		case 60://红绿蓝拉幕
		case 61://黄青紫闭幕
		case 62://黄青紫拉幕
		case 63://红色闭幕
		case 64://红色拉幕
		case 65://绿色闭幕
		case 66://绿色拉幕
		case 67://蓝色闭幕
		case 68://蓝色拉幕
		case 69://黄色闭幕
		case 70://黄色拉幕
		case 71://青色闭幕
		case 72://青色拉幕
		case 73://紫色闭幕
		case 74://紫色拉幕
		case 75://白色闭幕
		case 76://白色拉幕
			haoyida_curtain_effect(modeunite);

			break;
		case 77://正向七彩追光	
		case 78://反向七彩追光		
		case 79://正向红绿蓝追光
		case 80://反向红绿蓝追光
		case 81://正向黄青紫追光
		case 82://反向黄青紫追光		
			haoyida_Following_light(modeunite);
			break;

		case 83://七彩飘动 一个一色点
		case 84:	
		case 85:
		case 86:
		case 87:
		case 88:
			haoyida_83_88_effect(modeunite);
			break;
//---------- 89-112 跑动---------------
		case 89:
		case 90:
		case 91:
		case 92:
		case 93:
		case 94:
		case 95:
		case 96:
		case 97:
		case 98:
		case 99:
		case 100:
		case 101:
		case 102:
		case 103:
		case 104:
		case 105:
		case 106:
		case 107:
		case 108:
		case 109:
		case 110:
		case 111:
		case 112:
			 haoyida_89_112_effect(modeunite);
		 	break;
		case 113:
		case 114:
		case 115:
		case 116:
		case 117:
		case 118:
		case 119:
		case 120:
		case 121:
		case 122:
		case 123:
		case 124:
		case 125:
		case 126:
		case 127:
		case 128:
		case 129:
		case 130:
		case 131:
		case 132:
		case 133:
		case 134:
		case 135:
		case 136:
		case 137:
		case 138:
		case 139:
		case 140:
		case 141:
		case 142:
			haoyida_113_142_effect(modeunite);
			break;
		case 143:
		case 144:
		case 145:
		case 146:
		case 147:
		case 148:
		case 149:
		case 150:
		case 151:
		case 152:
		case 153:
		case 154:
		case 155:
		case 156:
		case 157:
		case 158:
		case 159:
		case 160:
		case 161:
		case 162:
		case 163:
		case 164:
		case 165:
		case 166:
			haoyida_143_166_effect(modeunite);
			break;

		case 167:
		case 168:
		case 169:
		case 170:
		case 171:
		case 172:
		case 173:
		case 174:
		case 175:
		case 176:
		case 177:
		case 178:
		case 179:
		case 180:
			haoyida_167_180_effect(modeunite);
			break;
		case 181:
		case 182:
		case 183:
		case 184:
		case 185:
		case 186:
			haoyida_181_186_effect(modeunite);
			break;
		case 187://闭幕拉幕2 同刷色 起点不一致 
		case 188:
		case 189:
		case 190:
		case 191:
		case 192:
			haoyida_187_192_effect(modeunite);


			break;
		case 193://跳变
		case 194:
		case 195:
			iotalink_magic_scene_relax(1,MAGIC_SCENE_JUMP);
		
			break;
		
		case 196://频闪
		case 197:
		case 198:
			iotalink_magic_scene_relax(1,MAGIC_SCENE_TWINKLE);
	 		
			break;
		
		case 199://渐变
		case 200:
		case 201:
		case 202:
		case 203:
		case 204:
			iotalink_magic_scene_relax(1,MAGIC_SCENE_BREATHE);//
			break;
		case 205://跑马
		case 206:
		case 207:
		case 208:
		case 209:
		case 210:
		case 211:

			Move_Pre();
			rgb_value_sync(); 
			wlt_ms_delay(magic_rate*1+20);	
			break;
		case 212://七彩能量->就是七彩跳变
			iotalink_magic_scene_relax(1,MAGIC_SCENE_JUMP);
			break;
		case 213://特别七色-->就是七色开幕
			haoyida_curtain_effect(modeunite+1);
			break;
		case 214://过渡流水  	
		case 215:
		case 216:
		case 217:
		case 218:
		case 219:
		case 220:
		//	haoyida_shade_light_transition(1);
			haoyida_214_220_effect();

			break;
		case 221://堆砌 
		case 222:
		case 223:
		case 224:
		case 225:
		case 226:
		case 227:
		case 228:
			haoyida_221_228_effect();	
			break;
		case 229://七彩渐变
		case 230:// 过渡
		case 231:
		case 232:
		case 233:
			iotalink_magic_scene_relax(1,MAGIC_SCENE_RELAX);//淡入淡出
			break;
		default :
		  	index_colorful_buffer_Move_Back(0, RGB_LED_NUM,modeunite ,modeunite,modeunite);
			wlt_ms_delay(magic_rate*0.5+50);
			rgb_value_sync(); //输出数据		
			break;
			
	}


}


/*
红 (Red)	0° / 360°
橙 (Orange)	30°
黄 (Yellow)	60°
绿 (Green)	120°
青 (Cyan)	180°
蓝 (Blue)	240°
紫 (Violet)	300 1,45°
*/
unsigned char  default_mode[110][38]=
{
	{0,0,0,0,0},// 在几个模式下循环
	{0,1,0,0,0},////正向幻彩 直接写
	{0,2,0,0,0},//反向幻彩 直接写
	{0,3,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,4,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},//七色明暗过渡
//红绿蓝明暗过渡	
	{0,5,2,100,50, 0,0,100,0,  0,120,100,0, 0,240,100,0 },
	{0,6,2,100,50, 0,0,100,0,  0,120,100,0, 0,240,100,0 },
//黄青紫明暗过渡
	{0,7,2,100,50, 0,60,100,0,  0,180,100,0, 1,45,100,0   },
	{0,8,2,100,50, 0,60,100,0,  0,180,100,0, 1,45,100,0 },
//明暗过渡x色 9-22	
	{1,9,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,10,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,11,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,12,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,13,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,14,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,15,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,16,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,17,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,18,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,19,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,20,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,21,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{1,22,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},

// 拖尾 23-38
	{0,23,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
//	{0,24,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
//七彩
	{0,24,2,100,50,  0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0, 0,0,100,0},

	
	{0,25,2,100,50, 0,0,100,0 },
	{0,26,2,100,50, 0,0,100,0 },
	{0,27,2,100,50, 0,120,100,0},
	{0,28,2,100,50, 0,120,100,0},
	{0,29,2,100,50, 0,240,100,0},
	{0,30,2,100,50, 0,240,100,0},
	{0,31,2,100,50, 0,30,100,0},
	{0,32,2,100,50, 0,30,100,0},
	{0,33,2,100,50, 0,180,100,0},
	{0,34,2,100,50, 0,180,100,0},
	{0,35,2,100,50, 1,45,100,0},
	{0,36,2,100,50, 1,45,100,0},
	{0,37,2,100,50, 0,0,0,0},
	{0,38,2,100,50, 0,0,0,0},

	
// 流水
	{0,39,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	{0,40,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	//红绿蓝
	{0,41,2,100,50, 0,0,100,0,  0,120,100,0, 0,240,100,0 },
	{0,42,2,100,50, 0,0,100,0,  0,120,100,0, 0,240,100,0 },
	//青黄紫
	{0,43,2,100,50, 0,180,100,0,   0,240,100,0, 1,45,100,0 },
	{0,44,2,100,50, 0,180,100,0,   0,240,100,0, 1,45,100,0 },
	//红绿
	{0,45,2,100,50, 0,0,100,0,   0, 120,100,0  },
	{0,46,2,100,50, 0,0,100,0,   0, 120,100,0  },
	//绿蓝
	{0,47,2,100,50, 0,120,100,0,   0, 240,100,0  },
	{0,48,2,100,50, 0,120,100,0,   0, 240,100,0 },
	//黄蓝流水
	{0,49,2,100,50, 0,60,100,0,   0, 240,100,0  },
	{0,50,2,100,50, 0,60,100,0,   0, 240,100,0 },

	//黄青流水
	{0,51,2,100,50, 0,60,100,0,   0, 180,100,0  },
	{0,52,2,100,50, 0,60,100,0,   0, 180,100,0 },
	//青紫流水
	{0,53,2,100,50, 0,180,100,0,   1, 45,100,0  },
	{0,54,2,100,50, 0,180,100,0,   1, 45,100,0 },
	//黑白流水 未用直接赋值
	{0,55,2,100,50, 0,180,100,0,   1, 45,100,0 },
	{0,56,2,100,50, 0,180,100,0,   1, 45,100,0},

//蓝 紫 青
	{0,57,2,100,50,  0,240,100,0, 1,45,100,0,  0,180,100,0,},
//蓝 绿 青
	{0,58,2,100,50,  0,240,100,0, 0,120,100,0, 0,180,100,0,},
//-------------
//白 红跑动
	{0,59,2,100,50,  0,0,0,0, 0,0,100,0},
//红绿跑动
	{0,60,2,100,50,  0,0,100,0, 0,120,100,0},
//正向绿底蓝点跑动
	{0,61,2,100,50,  0,120,100,0, 0,240,100,0},
//反向蓝底黄点跑动
	{0,62,2,100,50,  0,240,100,0, 0,60,100,0},
//反向黄底青点跑动
	{0,63,2,100,50,  0,60,100,0, 0,180,100,0},		
	//反向青底紫点跑动
	{0,64,2,100,50,  0,180,100,0, 1,45,100,0},	
//反向紫底白点跑动
	{0,65,2,100,50,  1,45,100,0, 0,0,0,0},	
//反向红底白点跑动
	{0,66,2,100,50,  0,0,100,0, 0,0,0,0},
//反向红底七色跑动
	{0,67,2,100,50,  0,0,100,0, 0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},
//正向绿底七色跑动 
	{0,68,2,100,50,  0,120,100,0, 0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},
//正向蓝底七色跑动
	{0,69,2,100,50,  0,240,100,0, 0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},
//反向黄底七色跑动
	{0,70,2,100,50,  0,60,100,0, 0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},
//正向青底七色跑动
	{0,71,2,100,50,  0,180,100,0, 0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},
//反向紫底七色跑动
	{0,72,2,100,50,1,45,100,0,  0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},
//正向白底七色跑动
	{0,73,2,100,50,  0,0,0,0 , 0,0,100,0, 0,60,100,0,    0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0 ,0,0,0,0,},

//-------------
//白红白流动
	{0,74,2,100,50,  0,0,0,0,   0,0,100,0},	
//正向白绿白流动	
	{0,75,2,100,50,  0,0,0,0,	0,120,100,0}, 
//	白蓝白流动
	{0,76,2,100,50,  0,0,0,0,	0,240,100,0}, 

//反向白黄白流动
	{0,77,2,100,50,  0,0,0,0,	0,60,100,0}, 

//正向白青白流动
	{0,78,2,100,50,  0,0,0,0,	0,180,100,0}, 
//正向白紫白流动
	{0,79,2,100,50,  0,0,0,0,	1,45,100,0}, 
	
//正向红白红流动
	{0,80,2,100,50,     0,0,100,0, 0,0,0,0 },	
//正向绿白绿流动
//正向蓝白蓝流动
//正向黄白黄流动
//正向青白青流动
//正向紫白紫流动
	{0,81,2,100,50,   0,120,100,0, 0,0,0,0,}, 
	{0,82,2,100,50,	  0,240,100,0,  0,0,0,0}, 
	{0,83,2,100,50,   0,60,100,0,   0,0,0,0}, 
	{0,84,2,100,50,   0,180,100,0,  0,0,0,0}, 
	{0,85,2,100,50,   1,45,100,0,    0,0,0,0}, 
//----------------------------------------------------
//正向蓝底绿点跑动
	{0,86,2,100,50,   0,240,100,0,	 0,120,100,0}, 
//正向红底绿点跑动
	{0,87,2,100,50,   0,0,100,0,	 0,120,100,0}, 
//反向蓝底红点跑动
	{0,88,2,100,50,   0,240,100,0,	 0,0,100,0}, 
//反向黄底青点跑动
	{0,89,2,100,50,   0,60,100,0,	 0,180,100,0},

//反向紫底黄点跑动
	{0,90,2,100,50,    1,45,100,0,	 0,60,100,0},
//反向黄底白点跑动
	{0,91,2,100,50,    0,60,100,0,	 0,0,0,0},
//反向白底黄点跑动
	{0,92,2,100,50,	 0,0,0,0 ,    0,60,100,0},
//----------------------------------------------------
//红黄交替渐变
	{0,93,2,100,50,	 0,0,100,0 ,    0,60,100,0},		
//红紫交替渐变
	{0,94,2,100,50,	 0,0,100,0 ,    1,45,100,0},
//绿青交替渐变
	{0,95,2,100,50,  0,120,100,0 ,   0,180,100,0},

//绿黄交替渐变
	{0,96,2,100,50,  0,120,100,0 ,   0,60,100,0},

//蓝紫交替渐变	
	{0,97,2,100,50,  0,240,100,0 ,   1,45,100,0},

//----------------------------------------------------
//青蓝200
	{0,98,2,100,50,  0,200,100,0 },
//红橙 15
	{0,99,2,100,50,  0,10,100,0 },

	{0,100,2,100,50,  0,10,100,0 , 0,60,100,0}


};


// 初始化sh
void  iotalink_234_mode_mode_init(void)
{

   unsigned char i=0,j=0 ,loop=(RGB_LED_NUM)/(MAGIC_SCENE_DATA.magicallcnt),num=0, num_tep=0; 

	for (i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
	{
	   for (j= 0; j<loop;j++)
	   {		   
			index_hsv_Move_Pre(0,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_hsv[i].sh,MAGIC_SCENE_DATA.magic_hsv[i].ss,0); 
			num++;//灯珠点
		   // if (num>=RGB_LED_NUM)break;
	   }
	   //if (num>=RGB_LED_NUM)break;
	}
	num_tep=num;
	for (i= num; i<RGB_LED_NUM_INCREASE; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
	{
		index_hsv_Move_Pre(0,RGB_LED_NUM, MAGIC_SCENE_DATA.magic_hsv[MAGIC_SCENE_DATA.magicallcnt-1].sh,MAGIC_SCENE_DATA.magic_hsv[i].ss,0);     
	}	   
	//rgb_value_sync();//输出
}

void haoyida_234_mode_init( int modeunite)
{

	switch (modeunite)
	{

		case 0://自动循环
			wlt_ble_remote_control(7);
			
			printf(" ---init ------> AUTO \n");
			break;
		case 1://正向幻彩
		
	
		case 2://反向幻彩
	
			break;
		case 3://正向七色明暗过渡
		case 4://反向七色明暗过渡
			iotalink_color_transition(7,1,&default_mode[4] , &MAGIC_SCENE_DATA);//解析出颜色
			haoyida_shade_light_transition(0); // 重置静态变量j和K
			break;
		case 5://正向红绿蓝明暗过渡
		case 6://反向红绿蓝明暗过渡
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			haoyida_shade_light_transition(0); // 重置静态变量j和K
			break;
		case 7://正向黄青紫明暗过渡
		case 8://反向黄青紫明暗过渡
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色
			haoyida_shade_light_transition(0); // 重置静态变量j和K
			break;
		
		case 9://正向六色明暗过渡红色
		case 10://反向六色明暗过渡红色
		case 11://正向六色明暗过渡绿色
		case 12://反向六色明暗过渡绿色
		case 13://正向六色明暗过渡蓝色
		case 14://反向六色明暗过渡蓝色
		case 15://正向六色明暗过渡青色
		case 16://反向六色明暗过渡青色
		case 17://正向六色明暗过渡黄色
		case 18://反向六色明暗过渡黄色			
		case 19://正向六色明暗过渡紫色
		case 20://反向六色明暗过渡紫色	
		case 21://正向六色明暗过渡白色	
		case 22://反向六色明暗过渡白色
			iotalink_color_transition(7,1,&default_mode[22] , &MAGIC_SCENE_DATA);//解析出颜色	
		
			break;

			
		case 23://正向七彩拖尾
		case 24://反向七彩拖尾
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
			
			break;
		case 25://正向红色拖尾
		case 26://反向红色拖尾
			iotalink_color_transition(1,1,&default_mode[26] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
		
			break;
		case 27://正向绿色拖尾
		case 28://反向绿色拖尾
			iotalink_color_transition(1,1,&default_mode[28] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
			
		
			break;
		case 29://正向蓝色拖尾
		case 30://反向蓝色拖尾
			iotalink_color_transition(1,1,&default_mode[30] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
		
			
			break;
		case 31://正向黄色拖尾
		case 32://反向黄色拖尾
			iotalink_color_transition(1,1,&default_mode[32] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
			break;
		case 33://正向青色拖尾
		case 34://反向青色拖尾
			iotalink_color_transition(1,1,&default_mode[34] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
			break;
		case 35://正向紫色拖尾
		case 36://反向紫色拖尾
			iotalink_color_transition(1,1,&default_mode[36] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
			break;
		case 37://正向白色拖尾
		case 38://反向白色拖尾
			iotalink_color_transition(1,1,&default_mode[38] , &MAGIC_SCENE_DATA);//解析出颜色
			mode_i = 0; mode_k = 0;  // 重置静态变量
			break;
//流水
		case 39://正向七彩流水
		case 40://反向七彩流水
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].r,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].g,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].b);
			}
			break;
		case 41://正向红绿蓝流水
		case 42://反向红绿蓝流水
		case 43://正向黄青紫流水
		case 44://反向黄青紫流水
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(3,1,&default_mode[modeunite] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].r,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].g,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].b);
			}
			break;
		case 45://正向红绿流水
		case 46://反向红绿流水
		case 47://正向绿蓝流水
		case 48://反向绿蓝流水
		case 49://正向黄蓝流水
		case 50://反向黄蓝流水
		case 51://正向黄青流水
		case 52://反向黄青流水
		case 53://正向青紫流水
		case 54://反向青紫流水
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(2,1,&default_mode[modeunite] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].r,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].g,MAGIC_SCENE_DATA.magic_rgb[i/(RGB_LED_NUM/2)].b);
			}
			break;
		case 55://正向黑白流水
		case 56://反向黑白流水
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(2,1,&default_mode[modeunite] , &MAGIC_SCENE_DATA);//解析出颜色
			
			MAGIC_SCENE_DATA.magic_rgb[0].r = 100;
			MAGIC_SCENE_DATA.magic_rgb[0].g = 100;
			MAGIC_SCENE_DATA.magic_rgb[0].b = 100;
			MAGIC_SCENE_DATA.magic_rgb[1].r= 0;
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			
			Color_Section(0,RGB_LED_NUM/3,100,rgb_colorful_values[0]);
			Color_Section(0,RGB_LED_NUM/3,100,rgb_colorful_values[1]);
			Color_Section(0,RGB_LED_NUM/3,100,rgb_colorful_values[2]);
			Color_Section(RGB_LED_NUM/2,RGB_LED_NUM,0,rgb_colorful_values[0]);	
			Color_Section(RGB_LED_NUM/2,RGB_LED_NUM,0,rgb_colorful_values[1]);
			Color_Section(RGB_LED_NUM/2,RGB_LED_NUM,0,rgb_colorful_values[2]);

			
			break;
		case 57://七彩闭幕
		case 58://七彩拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 59://红绿蓝闭幕
		
		case 60://红绿蓝拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 61://黄青紫闭幕
		case 62://黄青紫拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 63://红色闭幕
		case 64://红色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[26] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;
		case 65://绿色闭幕
		case 66://绿色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[28] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;
		case 67://蓝色闭幕
		case 68://蓝色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[30] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;
		case 69://黄色闭幕
		case 70://黄色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[32] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;
		case 71://青色闭幕
		case 72://青色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[34] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;
		case 73://紫色闭幕
		case 74://紫色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[36] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;
		case 75://白色闭幕
		case 76://白色拉幕
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(1,1,&default_mode[38] , &MAGIC_SCENE_DATA);//解析出颜色
			MAGIC_SCENE_DATA.magic_rgb[1].r = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].g = 0;
			MAGIC_SCENE_DATA.magic_rgb[1].b = 0;
			MAGIC_SCENE_DATA.magicallcnt = 2;
			break;

		
		case 77://正向七彩追光
		case 78://反向七彩追光
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 79://正向红绿蓝追光
		case 80://反向红绿蓝追光
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 81://正向黄青紫追光
		case 82://反向黄青紫追光
			mode_i = 0; mode_k = 0;  // 重置静态变量
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色
			break;

//--------------------83-88-------------------			
		case 83://正向七彩飘动
		case 84://反向七彩飘动
		
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			// for (int i= 0; i<RGB_LED_NUM; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
			// {
			// 	rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i%7].r,MAGIC_SCENE_DATA.magic_rgb[i%7].g,MAGIC_SCENE_DATA.magic_rgb[(i%7)].b);
			// }
			// break;

			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				// 每6个灯为一组同色，7色循环
				uint8_t color_idx = (i / 6) % 7;
				rgb_colorful_buffer_set(i,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].r,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].g,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].b
				);
			}
			break;

		case 85://正向红绿蓝飘动
		case 86://反向红绿蓝飘动
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			// for (int i= 0; i<RGB_LED_NUM; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
			// {
			// 	rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i%3].r,MAGIC_SCENE_DATA.magic_rgb[i%3].g,MAGIC_SCENE_DATA.magic_rgb[(i%3)].b);
			// }
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				// 每6个灯为一组同色，7色循环
				uint8_t color_idx = (i / 6) % 3;
				rgb_colorful_buffer_set(i,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].r,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].g,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].b
				);
			}
			break;
		case 87://正向黄青紫飘动
		case 88://反向黄青紫飘动
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色
			// for (int i= 0; i<RGB_LED_NUM; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
			// {
			// 	rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i%3].r,MAGIC_SCENE_DATA.magic_rgb[i%3].g,MAGIC_SCENE_DATA.magic_rgb[(i%3)].b);
			// }
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				// 每6个灯为一组同色，7色循环
				uint8_t color_idx = (i / 6) % 3;
				rgb_colorful_buffer_set(i,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].r,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].g,
					MAGIC_SCENE_DATA.magic_rgb[color_idx].b
				);
			}
			break;
//---------------------------------------
		case 89://正向红色跑动
		case 90://反向红色跑动
			iotalink_color_transition(1,1,&default_mode[26] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 91://正向绿色跑动			
		case 92://反向绿色跑动
			iotalink_color_transition(1,1,&default_mode[28] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 93://正向蓝色跑动
		case 94://反向蓝色跑动
			iotalink_color_transition(1,1,&default_mode[30] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 95://正向黄色跑动
		case 96://反向黄色跑动
			iotalink_color_transition(1,1,&default_mode[32] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 97://正向青色跑动
		case 98://反向青色跑动
			iotalink_color_transition(1,1,&default_mode[34] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 99://正向紫色跑动
		case 100://反向紫色跑动
			iotalink_color_transition(1,1,&default_mode[36] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 101://正向白色跑动
		case 102://反向白色跑动
			iotalink_color_transition(1,1,&default_mode[38] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		
		case 103://正向七色跑动
		case 104://反向七色跑动
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 105://正向红绿蓝跑动
		case 106://反向红绿蓝跑动
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 107://正向黄青紫跑动
		case 108://反向黄青紫跑动
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 109://正向蓝紫青黄跑动
		case 110://反向蓝紫青黄跑动
			iotalink_color_transition(3,1,&default_mode[57] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 111://正向蓝绿青黄跑动
		case 112://反向蓝绿青黄跑动
			iotalink_color_transition(3,1,&default_mode[58] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
//---------------------------------------		
		case 113://正向白底红点跑动
		case 114://反向白底红点跑动

			iotalink_color_transition(2,1,&default_mode[59] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}			
			break;
		case 115://正向红底绿点跑动
		case 116://反向红底绿点跑动
			iotalink_color_transition(2,1,&default_mode[60] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 117://正向绿底蓝点跑动
		case 118://反向绿底蓝点跑动
				iotalink_color_transition(2,1,&default_mode[61] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 119://正向蓝底黄点跑动
		case 120://反向蓝底黄点跑动
			iotalink_color_transition(2,1,&default_mode[62] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 121://正向黄底青点跑动
		case 122://反向黄底青点跑动
			iotalink_color_transition(2,1,&default_mode[63] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 123://正向青底紫点跑动
		case 124://反向青底紫点跑动
			iotalink_color_transition(2,1,&default_mode[64] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;

		case 125://正向紫底白点跑动
		case 126://反向紫底白点跑动
			iotalink_color_transition(2,1,&default_mode[65] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 127://正向红底白点跑动
		case 128://反向红底白点跑动
			iotalink_color_transition(2,1,&default_mode[66] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;

		case 129://正向红底七色跑动
		case 130://反向红底七色跑动
		
			iotalink_color_transition(8,1,&default_mode[67] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;

			break;
		case 131://正向绿底七色跑动	
		case 132://反向绿底七色跑动
			iotalink_color_transition(8,1,&default_mode[68] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 133://正向蓝底七色跑动
		case 134://反向蓝底七色跑动
			iotalink_color_transition(8,1,&default_mode[69] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 135://正向黄底七色跑动
		case 136://反向黄底七色跑动
		
			iotalink_color_transition(8,1,&default_mode[70] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;

		case 137://正向青底七色跑动
		case 138://反向青底七色跑动
			iotalink_color_transition(8,1,&default_mode[71] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;		
		case 139://正向紫底七色跑动
		case 140://反向紫底七色跑动
			iotalink_color_transition(8,1,&default_mode[72] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 141://正向白底七色跑动
		case 142://反向白底七色跑
			iotalink_color_transition(8,1,&default_mode[73] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;

//---------------------------------------2026年3月22日	
		case 143://正向白红白流动
		case 144://反向白红白流动
			iotalink_color_transition(2,1,&default_mode[74] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			
			break;
		case 145://正向白绿白流动
		case 146://反向白绿白流动
			iotalink_color_transition(2,1,&default_mode[75] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}


			break;
		case 147://正向白蓝白流动
		case 148://反向白蓝白流动
			iotalink_color_transition(2,1,&default_mode[76] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}


			break;
		case 149://正向白黄白流动
		case 150://反向白黄白流动
			iotalink_color_transition(2,1,&default_mode[77] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			break;
		case 151://正向白青白流动
		case 152://反向白青白流动
			iotalink_color_transition(2,1,&default_mode[78] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			break;
		case 153://正向白紫白流动
		case 154://反向白紫白流动
			iotalink_color_transition(2,1,&default_mode[79] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}


			break;
		case 155://正向红白红流动
		case 156://反向红白红流动
			iotalink_color_transition(2,1,&default_mode[80] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			break;
		case 157://正向绿白绿流动
		case 158://反向绿白绿流动
			iotalink_color_transition(2,1,&default_mode[81] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			break;
		case 159://正向蓝白蓝流动
		case 160://反向蓝白蓝流动
			iotalink_color_transition(2,1,&default_mode[82] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			break;
		case 161://正向黄白黄流动
		case 162://反向黄白黄流动
			iotalink_color_transition(2,1,&default_mode[83] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}

			break;
		case 163://正向青白青流动
		case 164://反向青白青流动
			iotalink_color_transition(2,1,&default_mode[84] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}


			break;
		case 165://正向紫白紫流动
		case 166://反向紫白紫流动
			iotalink_color_transition(2,1,&default_mode[85] , &MAGIC_SCENE_DATA);//解析出颜色
			for(int i=0;i<RGB_LED_NUM;i++) rgb_colorful_buffer_set(i,0,0,0);//先清0防串色
			for(int i=0;i<RGB_LED_NUM;i++)
			{
				int m = i % 12;
				if(m < 3) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);//3色0
				else if(m < 6) rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);//3色1
				else rgb_colorful_buffer_set(i,0,0,0);//6黑
			}
			break;
//--------------------------------------------------------------------------------------------------------			
		case 167://正向蓝底绿点跑动
		case 168://反向蓝底绿点跑动

			iotalink_color_transition(2,1,&default_mode[86] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}
			break;
		case 169://正向红底绿点跑动
		case 170://反向红底绿点跑动
			iotalink_color_transition(2,1,&default_mode[87] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}

			break;
		case 171://正向蓝底红点跑动
		case 172://反向蓝底红点跑动
			iotalink_color_transition(2,1,&default_mode[88] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}

			break;
		case 173://正向黄底青点跑动
		case 174://反向黄底青点跑动
			iotalink_color_transition(2,1,&default_mode[89] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}

			break;
		case 175://正向紫底黄点跑动
		case 176://反向紫底黄点跑动
			iotalink_color_transition(2,1,&default_mode[90] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}

			break;
		case 177://正向黄底白点跑动
		case 178://反向黄底白点跑动
			iotalink_color_transition(2,1,&default_mode[91] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}

			break;
		case 179://正向白底黄点跑动
		case 180://反向白底黄点跑动
			iotalink_color_transition(2,1,&default_mode[92] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<6; i++)//6点同色
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[1].r,MAGIC_SCENE_DATA.magic_rgb[1].g,MAGIC_SCENE_DATA.magic_rgb[1].b);
			}
			for (int i= 6; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r/5,MAGIC_SCENE_DATA.magic_rgb[0].g/5,MAGIC_SCENE_DATA.magic_rgb[0].b/5);
			}

			break;
//--------------------------------------------------------------------------------------------------------	

		case 181://正向七彩刷色
		case 182://反向七彩刷色
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);
			}

			break;
		case 183://正向红绿蓝刷色
		case 184://反向红绿蓝刷色
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);
			}
			break;
		case 185://正向黄青紫刷色
		case 186://反向黄青紫刷色
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色	
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);
			}
			break;
//--------------------------------------------------------------------------------------------------------	

		case 187://七彩刷色闭幕
		case 188://七彩刷色拉幕
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);
			}

		
			break;
		case 189://红绿蓝刷色闭幕
		case 190://红绿蓝刷色拉幕
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);
			}
			break;

		case 191://黄青紫刷色闭幕
		case 192://黄青紫刷色拉幕
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色	
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[0].r,MAGIC_SCENE_DATA.magic_rgb[0].g,MAGIC_SCENE_DATA.magic_rgb[0].b);
			}
			break;
//--------------------------------------------------------------------------------------------------------	

		case 193://七色跳变
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 194://红绿蓝跳变
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 195://黄青紫跳变
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色	
			break;
		case 196://七色频闪
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 197://红绿蓝频闪
			iotalink_color_transition(3,1,&default_mode[6] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 198://黄青紫频闪
			iotalink_color_transition(3,1,&default_mode[8] , &MAGIC_SCENE_DATA);//解析出颜色	
			break;
		case 199://七色渐变
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 200://红黄交替渐变
			iotalink_color_transition(2,1,&default_mode[93] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 201://红紫交替渐变
			iotalink_color_transition(2,1,&default_mode[94] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 202://绿青交替渐变
			iotalink_color_transition(2,1,&default_mode[95] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 203://绿黄交替渐变
			iotalink_color_transition(2,1,&default_mode[96] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 204://蓝紫交替渐变
			iotalink_color_transition(2,1,&default_mode[97] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
//--------------------------------------------------------------------------------------------------------			
		case 205://红色跑马
			iotalink_color_transition(1,1,&default_mode[67] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}
			break;
		case 206://绿色跑马
			iotalink_color_transition(1,1,&default_mode[68] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}

			break;
		case 207://蓝色跑马
			iotalink_color_transition(1,1,&default_mode[69] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}
			break;
		case 208://黄色跑马
			iotalink_color_transition(1,1,&default_mode[70] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}
			break;
		case 209://青色跑马
			iotalink_color_transition(1,1,&default_mode[71] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}

			break;
		case 210://紫色跑马
			iotalink_color_transition(1,1,&default_mode[72] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}

			break;
		case 211://白色跑马
			iotalink_color_transition(1,1,&default_mode[73] , &MAGIC_SCENE_DATA);//解析出颜色
			for (int i= 0; i<RGB_LED_NUM; i++)
			{
				uint8_t mod = i % 9;
				if(mod <= 2)
				{
					rgb_colorful_values[i][0] = MAGIC_SCENE_DATA.magic_rgb[0].r;
					rgb_colorful_values[i][1] = MAGIC_SCENE_DATA.magic_rgb[0].g;
					rgb_colorful_values[i][2] = MAGIC_SCENE_DATA.magic_rgb[0].b;
				}
				else
				{
					rgb_colorful_values[i][0] = 0;
					rgb_colorful_values[i][1] = 0;
					rgb_colorful_values[i][2] = 0;
				}
			}

			break;
		case 212://七彩能量
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 213://特别七色25点开幕
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 214://红橙暗亮暗过渡流水		
			iotalink_color_transition(1,1,&default_mode[99] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 215://黄绿暗亮暗过渡流水
			iotalink_color_transition(1,1,&default_mode[70] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 216://绿色暗亮暗过渡流水
			iotalink_color_transition(1,1,&default_mode[68] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 217://青蓝暗亮暗过渡流水
			iotalink_color_transition(1,1,&default_mode[98] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 218://蓝色暗亮暗过渡流水
			iotalink_color_transition(1,1,&default_mode[71] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 219://紫色暗亮暗过渡流水
			iotalink_color_transition(1,1,&default_mode[72] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 220://红色暗亮暗过渡流水
			iotalink_color_transition(1,1,&default_mode[67] , &MAGIC_SCENE_DATA);//解析出颜色	
			break;
		case 221://七色堆砌
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 222://橙色堆砌
			iotalink_color_transition(1,1,&default_mode[99] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 223://黄绿堆砌
			iotalink_color_transition(1,1,&default_mode[70] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 224://绿色堆砌
			iotalink_color_transition(1,1,&default_mode[68] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 225://青蓝堆砌
			iotalink_color_transition(1,1,&default_mode[98] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 226://蓝色堆砌
			iotalink_color_transition(1,1,&default_mode[71] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 227://紫色堆砌
			iotalink_color_transition(1,1,&default_mode[72] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 228://红色堆砌
			iotalink_color_transition(1,1,&default_mode[67] , &MAGIC_SCENE_DATA);//解析出颜色	
			break;
		case 229://七彩渐变
		case 230://七彩过渡
			iotalink_color_transition(7,1,&default_mode[24] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 231://红紫过渡
			iotalink_color_transition(2,1,&default_mode[94] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 232://黄白过渡
			iotalink_color_transition(2,1,&default_mode[92] , &MAGIC_SCENE_DATA);//解析出颜色
			break;
		case 233://黄橙过渡
			iotalink_color_transition(2,1,&default_mode[100] , &MAGIC_SCENE_DATA);//解析出颜色
			break;

	}

}

#endif
/*
红 (Red)	0° / 360°
橙 (Orange)	30°
黄 (Yellow)	60°
绿 (Green)	120°
青 (Cyan)	180°
蓝 (Blue)	240°
紫 (Violet)	300 1,45°
*/
unsigned char  default_scene[33+1][38]=
{
	{2,0,0,100,0,255,255,0,100,1,104,100,0,0,132,100,0,255,255,0,100,0,0,100,0,0,139,100,0},
	{2,1,0,100,0,0,0,100,0,0,0,0,0,0,0,100,0,0,0,0,0,0,0,100,0,0,0,0,0},//1 -》
	{2,2,0,100,0,0,0,100,0,0,15,100,0,0,40,100,0,0,0,100,0,0,15,100,0,0,40,100,0},//2
	
	{4,3,2,100,2, 0,0,100,0, 0,0,100,0 ,0,45,100,0 ,0,45,100,0,0,0,100,0, 0,0,100,0},//3
	
	{4,4,2,100,100,0,45,100,0,0,120,100,0,0,180,100,0,0,240,100,0,1,24,100,0,0,0,100,0},//4
	{5,5,0,100, 0,0,117,100, 0,0,0,100, 0,1,49,100, 0,0,240,100,0},//music 用 5
	{2,6,2,100,0,0,38,15,0,0,83,90,0,0,65,93,0,0,48,100,0,0,0,100,0,0,0,100,0},// 火焰底色用 6
	{4,7,2,100,50,0,3,100,0,0,23,100,0,0,5,100,0,0,20,100,0},//火焰底色用 4-      7 test
	
	{4,8,2,100,50,0,0,100,0,0,120,100,0,0,120,100,0,0,240,100,0,0,240,100,0,0,0,100,0,0,0,100,0,0,0,100,0},
	{4,9,2,100,50,0},
	{4,10,2,100,50},
	
	{0,11,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	
	{4,12,2,100,50,0,226,100,0},
	
	{4,13,0,0,0},
	{4,14,0,0,0},
//睡眠
	{4,15,2,32, 10,  0,41,100,0},
	
//	{4,16,2,100,34, 0,243,100,100,    0,243,100,5,   0,243,100,0,   0,243,100,5},
	{4,16,2,100,34, 0,243,100,0 ,0,0,0,0,0,243,100,0 ,0,0,0,0},
	{4,17,2,100,50, 0,122,100,0 ,0,0,0,0,0,122,100,0,0,0,0,0},
	
	{4,18,2,81,34, 0,0,0,0},
	{4,19,2,100,34, 0,0,0,0},
	
	{1,20,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	
	{0,21,2,100,50, 0,0,100,0, 0,30,100,0, 0,60,100,0, 0,120,100,0, 0,180,100,0, 0,140,100,0 ,1,45,100,0},
	
	{4,22,0,0,0},
	{4,23,0,0,0},
	{4,24,0,0,0},
	{4,25,0,0,0},

	{4,26,2,100,50,1,62,100,0,1,37,100,0,0,44,100,0,0,51,100,0},
	
	{4,27,0,0,0},

	{0,28,2, 100,50, 0,240,100,0,0,0,100,0,0,120,0,0,0,240,100,0,0,0,100,0,0,120,0,0},

	{0,29,2,100,100,0,0,100,0,0,120,100,0,0,240,100,0},///29 30用

};

/*>>>>>>> 载入静态数据，不需要再循环体一直写入数据在这里写入 <<<<<<<*/
/*>>>>>>>	 		幻彩情景静态数据初始化 							 <<<<<<<*/
 void iotalink_magic_process_init (void )
 {

 
	MAGIC_SCENE_DATA.magic_hsv[0].sv = 100;
	printf("iotalink_magic_process_init \n");
	// 设置场景重置标记
	scene_reset_flag = true;
	//rgb_colorful_buffer_clean();
	//rgb_value_sync();//输出


	if(sg_light_ctrl_data.mode ==CUSTOME_MODE)
	{
			//场景

		 haoyida_234_mode_init(sg_light_ctrl_data.custome_unit);
			
	}
	else 
	{

	 	//场景
		 switch (sg_light_ctrl_data.magicunit)
	    {
			case 1:
			case 2:	
			
				break;

			case 3:
				// iotalink_color_transition(6,5,&default_scene[4] , &MAGIC_SCENE_DATA);//解析出颜色
				// for (int i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
				// {
				// 	rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i].r,MAGIC_SCENE_DATA.magic_rgb[i].g,MAGIC_SCENE_DATA.magic_rgb[i].b);
				// }

			break;

			case 4://烛光
			
				break;
			case 5: // 烟花：七色 + 无色随机显示
				break;
			case 6: // 聚会：七色随机频闪
				break;
			case 7: // 约会：红粉紫过渡渐变（每到渐变到一种颜色时，闪一下）
				break;
			case 8: // 星空：青蓝流动
				break;
			case 9: // 浪漫：红粉紫随机显示（三个点一个颜色）
				break;
			case 10: // 迪斯科：七色随机显示（一个点一个颜色），全部点数都显示
				break;
			 case 11:
				
				break;	
			case 12: // 电影：青蓝色静态
				iotalink_color_transition(1,1,&default_scene[12] , &MAGIC_SCENE_DATA);//解析出颜色
			 	//iotalink_magic_scene_static();//写入颜色
				break;
			case 13: // 圣诞夜：七色随机显示 + 无色随机显示（三个点一个颜色）3秒钟，再向上跑动3秒，向下跑动3秒时间

				colorful_paoma_init();
				break;
			case 14: // 流水：白色流动
				break;
			case 15: // 睡眠：暖光10%常亮，橙光由循环体做呼吸
			{
				// 暖光 10% 常亮
				wlt_led_pwm_set_duty(LED_PWM_CH_0, 10);
				// RGB 从熄灭开始，由循环体做橙光呼吸
				rgb_colorful_buffer_clean();
				rgb_value_sync();
			}
				break;
			case 16: // 海洋：青蓝色流动 待优化颜色

				rgb_colorful_buffer_clean();
			
				iotalink_color_transition(4,5,&default_scene[16] , &MAGIC_SCENE_DATA);//解析出颜色
				//iotalink_magic_scene_static();//写入颜色
				for (int i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
				{
					rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i].r,MAGIC_SCENE_DATA.magic_rgb[i].g,MAGIC_SCENE_DATA.magic_rgb[i].b);
				}

			
				break;
			case 17: // 森林：绿黄色流动

				rgb_colorful_buffer_clean();
			
				iotalink_color_transition(4,5,&default_scene[17] , &MAGIC_SCENE_DATA);//解析出颜色
			 ///	iotalink_magic_scene_static();//写入颜色
				for (int i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组:MAGIC_SCENE_DATA.magicallcnt（过渡色在解析里加）
				{
					rgb_colorful_buffer_set(i,MAGIC_SCENE_DATA.magic_rgb[i].r,MAGIC_SCENE_DATA.magic_rgb[i].g,MAGIC_SCENE_DATA.magic_rgb[i].b);
				}
				break;
			case 18: // 阅读：暖光100%亮度（与循环体一致，避免进场景闪旧色）
				rgbsingleColor(0, 0, 0);
				rgb_value_sync();
				wlt_led_pwm_set_duty(LED_PWM_CH_0, 100);
				break;
			case 19: // 工作：白光40，暖光80%亮度（与循环体一致）
				rgbsingleColor(100, 100, 100);
				rgb_value_sync();
				wlt_led_pwm_set_duty(LED_PWM_CH_0, 80);
				break;
			case 20: // 炫彩：七彩流动 不过渡
				iotalink_color_transition(7,2,&default_scene[20] , &MAGIC_SCENE_DATA);//解析出颜色
				//iotalink_magic_scene_static();//写入颜色
				break;

				
			case 21: // 柔和：七彩渐变过渡（亮度100%）

				iotalink_color_transition(7,1,&default_scene[21] , &MAGIC_SCENE_DATA);//解析出颜色

				break;
			
			case 22: // 结婚纪念日：红粉紫随机跳变
				break;
			case 23: // 雪花：白色+无色随机显示（一个点一个颜色），白色到无色需要渐变过程
				break;
			case 24: // 火焰：顶部显示偏黄色，底部显示偏红色，中间是两种颜色的渐变过程，随机显示颜色的占比

				break;
			case 25: // 闪电：白色闪屏（白色显示时间和闪屏速度随机）
			
				break;
			case 26: // 情人节：红粉紫随机流动
				// iotalink_color_transition(3,7,&default_scene[26] , &MAGIC_SCENE_DATA);//解析出颜色
				// iotalink_magic_scene_static();//写入颜色
				break;

			case 27: // 万圣节：橙色渐变
				break;

			case 28: // 报警：白色+蓝牙+无色 随机显示（三个点一个颜色）
				iotalink_color_transition(6,1,&default_scene[28] , &MAGIC_SCENE_DATA);//解析出颜色
				iotalink_magic_scene_static();//写入颜色
				break;


			// case 29: // 时光机：正向蓝白色渐变流动
			// case 30: // 时光机2：反向蓝白色渐变流动
			// 		iotalink_color_transition(3,1,&default_scene[29] , &MAGIC_SCENE_DATA);//解析出颜色
					
			// 	break;
			// case 31: // 流星：正向蓝底白色流动
			// case 32: // 流星2：反向蓝底白色流动
			// 	colorful_meteor_init();

			// 	break;
			// case 33: // 烟花秀：七彩流动（七彩颜色+无色随机发送），三个点一个颜色，中间在隔一个无色
		
			// 	break;

			 break;
			 case 100://内置
				 iotalink_color_transition(6,5,&default_scene[3] , &MAGIC_SCENE_DATA);//解析出颜色
				 iotalink_magic_scene_static();//写入颜色
				 break;
			 case 101: //涡流 
				 iotalink_color_transition(6,5,&default_scene[4] , &MAGIC_SCENE_DATA);//解析出颜色
				 iotalink_magic_scene_static();//写入颜色
				 break;
			 case 102://脉搏 全彩
			 
					iotalink_mode_caihong_init();
			
				 break;

			 case 108: 
				 //火焰 19
				 
				 iotalink_color_transition(4,5,&default_scene[7] , &MAGIC_SCENE_DATA);//底色
				 rgb_colorful_buffer_clean();//清空原数据
				 
				 break;
			 case 109:
				 iotalink_color_transition(6,5,&default_scene[0] , &MAGIC_SCENE_DATA);//解析出颜色
				 iotalink_magic_scene_static();//写入颜色
				 break;
			 case 110:
				 iotalink_color_transition(6,5,&default_scene[1] , &MAGIC_SCENE_DATA);
				 iotalink_magic_scene_static();
				 break;
			 case 111:
				 iotalink_color_transition(6,5,&default_scene[2] , &MAGIC_SCENE_DATA);
				 iotalink_magic_scene_static();
				 break;
				 
				break; 
			 default://200（自定义部分）

					//好易达场景

		 		
			 break; 	 
		}	 
	}
 }

void iotalink_magic_lantern_process (void * argv)
{


	static unsigned char  i=0,num=0;

//	sg_light_ctrl_data.magicunit =3;
	while (1)
	{

		if( sg_light_ctrl_data.switch_status)
		{
			static unsigned char   i=0,num=0;

		switch(sg_light_ctrl_data.mode)
		{
			case WHITE_MODE:

				//wlt_light_set_rgbcw(100,100,0,0,0);
				wlt_light_set_rgbcw(sg_light_ctrl_data.target_val.white,sg_light_ctrl_data.target_val.warm,0,0,0);
				break;	
			
			case COLOR_MODE:
				
				//wlt_light_set_rgbcw(0,0,100,0,0);
				wlt_light_set_rgbcw(0,0,sg_light_ctrl_data.target_val.red,sg_light_ctrl_data.target_val.green,sg_light_ctrl_data.target_val.blue);

			
				break;
			case SCENE_MODE:
			//if(sg_light_ctrl_data.mode == SCENE_MODE)
			{	
				// 协同颜色亮度渐变用
				//iotalink_rgb_relax();

				switch (sg_light_ctrl_data.magicunit)//场景号
				{
					case 1://日出    过渡流动
						wlt_mode_sunup();
						break;

					case 2://日落   过渡流动
						wlt_mode_sundown();	
						break;

					case 3://生日   
						wlt_birthday();
						// Move_Mun_Pre(30);
						// rgb_value_sync(); 
					    // wlt_ms_delay(magic_rate*0.35+2);
						break;

					case 4://烛光
						wlt_candlelight();
						// wlt_ms_delay(magic_rate*0.35+2);
						break;

					case 5: // 烟花
						colorful_firework();//*
						break;

					case 6: // 聚会：七色随机频闪
						wlt_juhui();
						break;

					case 7: // 约会：红粉紫过渡渐变
						wlt_yuehui();
						break;

					case 8: // 星空：随机闪
						star_twinkle();//*
						break;

					case 9: // 浪漫：红粉紫随机显示（三个点一个颜色）
						wlt_romance();
						break;

					case 10: // 迪斯科：
						wlt_disco_mode();//*原花落
						break;

					case 11: // 彩虹：
						colorful_rainbow_run();
						// wlt_ms_delay(magic_rate*1+20);
						break;

					case 12: // 电影：青蓝色静态oo
						singleColor(226,100,50);
						rgb_value_sync();
						wlt_ms_delay(100);				
						break;

					case 13: // 圣诞夜：七色随机显示 + 无色随机显示（三个点一个颜色）3秒钟，再向上跑动3秒，向下跑动3秒时间
						wlt_Christmas_mode();
						// Move_Pre();
						// rgb_value_sync(); 
						// wlt_ms_delay(magic_rate*1+20);
						break;

					case 14: // 流水：白色流动
						wlt_runningwater_mode();
						//colorful_test2_2();
						break;

				case 15: // 睡眠：暖光10%常亮 + 橙光R255/G50淡入淡出呼吸
				{
					/* 橙光呼吸：env 0~200 三角波，每帧 ±1，10ms 一帧，约 4s 周期。
					 * env=200 时 R=255、G=50；env=0 时熄灭。暖光 PWM 由初始化设为 10% 常亮。
					 */
					const u16 breath_max      = 200;
					const u16 breath_delay_ms = 10;
					static u16 breath_phase = 0;   // 0:渐亮 1:渐暗
					static u16 env          = 0;

					if (0 == breath_phase) {
						env++;
						if (env >= breath_max) {
							env = breath_max;
							breath_phase = 1;
						}
					} else {
						env--;
						if (env == 0) {
							breath_phase = 0;
						}
					}

					rgbsingleColor((u8)((u32)255u * env / (u32)breath_max),
					               (u8)((u32)50u  * env / (u32)breath_max), 0);
					rgb_value_sync();
					wlt_ms_delay(breath_delay_ms);
				}
					break;

					case 16: // 海洋：青蓝色流动 
						Move_Mun_Back(36);
						rgb_value_sync(); 
						wlt_ms_delay(magic_rate*0.5+10);		
						break;

					case 17: // 森林：绿黄色流动
						Move_Mun_Back(36);
						rgb_value_sync();
						wlt_ms_delay(magic_rate*0.3 + 5);
						break;

					case 18: // 阅读：暖光100%亮度
						rgbsingleColor(0, 0, 0);
						rgb_value_sync();
						wlt_led_pwm_set_duty(LED_PWM_CH_0, 100);
						wlt_ms_delay(100);
						break;

					case 19: // 工作：白光40，暖光80%亮度
						rgbsingleColor(100, 100, 100);
						rgb_value_sync();
						wlt_led_pwm_set_duty(LED_PWM_CH_0, 80);
						wlt_ms_delay(100);
						break;

					case 20: // 炫彩：七彩随机流动
						// for (int i= 0; i<MAGIC_SCENE_DATA.magicallcnt; i++)//颜色组
						// {
						// 	if (LOCAL_MAGIC_MODE==0||sg_light_ctrl_data.magicunit!=20)break;//>>!!!解决延时造成的无法及时切换
						// 	index_rgb_Move_Back(0, RGB_LED_NUM, magic_rgb_relax[i].r, magic_rgb_relax[i].g, magic_rgb_relax[i].b);
						// 	iotalink_rgb_relax_1(30);
						// }
						wlt_Colorful_mode();
						break;

					case 21: // 柔和：七彩渐变过渡（亮度100%）
						// iotalink_magic_scene_relax(1,MAGIC_SCENE_BREATHE);
						// wlt_ms_delay(magic_rate+2);	
						wlt_gentle_mode();
						break;

					case 22: // 结婚纪念日：红粉紫随机跳变
						wlt_wedding_mode();
						//wlt_ms_delay(magic_rate*10+100);	
						break;

					case 23: // 雪花：白色+无色随机显示（一个点一个颜色），白色到无色需要渐变过程
						wlt_snowflakes_mode();//*
						break;

					case 24: // 火焰：，中间是两种颜色的渐变过程，随机显示颜色的占比
						wlt_fire_mode();//*
						break;

					case 25: // 闪电：白色闪屏（白色显示时间和闪屏速度随机） 用的炫龙
						wlt_lightning_mode();
						break;

					case 26: // 情人节：红粉紫随机流动
						// iotalink_magic_scene_relax(2,MAGIC_SCENE_BREATHE);
						// wlt_ms_delay(magic_rate+2); 
						wlt_valentine_mode();
						break;

					case 27: // 万圣节：（粉黄收缩）
						wlt_hallowmas_mode();
						break;

					case 28: // 报警：白色+蓝牙+无色 随机显示（三个点一个颜色）
						wlt_110_mode();
						break;

					// case 29: // 时光机：正向蓝白色渐变流动
					// //todo
					// 	wlt_29_mode();
					// 	break;
					// case 30: // 时光机2：反向蓝白色渐变流动
					// //todo
					// 	wlt_30_mode();
					// 	break;
					// case 31: // 流星：正向蓝底白色流动 
					// 	Move_Back();
					// 	rgb_value_sync();
					// 	wlt_ms_delay(magic_rate*2);
					// 	break;
					// case 32: // 流星2：反向蓝底白色流动

					// 	Move_Pre();
					// 	rgb_value_sync();
					// 	wlt_ms_delay(magic_rate*2);
					// 	break;

					// case 33: // 烟花秀：七彩流动（七彩颜上升尾部逐渐变暗)
					
					// 	wlt_33_mode();
						
					// 	break;

					case 29:
					case 150:  //新增时光机1：正向蓝白色渐变流动，增加过渡色，优化颜色
						wlt_timemachine1_mode();
						break;

					case 30:
					case 152:  //新增时光机2：
						wlt_timemachine2_mode();
						break;

					case 31:
					case 154:  //新增流星1：
						wlt_meteor1_mode();
						break;

					case 32:
					case 155:  //新增流星2：
						wlt_meteor2_mode();
						break;

					case 33:
					case 156:  //新增烟花秀：
						wlt_fireworkshow_mode();
						break;



//-----------------------------------------------------------------------------------------------------------/						
					case 100:	
					case 101:
					//	colorful_test4();
						Move_Pre();
						rgb_value_sync(); 
					    wlt_ms_delay(magic_rate*0.35+2);
						
						break;			
					case 102://彩虹	
					
						iotalink_mode_caihong_sync();
						wlt_ms_delay(magic_rate*0.35+2);
					
						break;					


					case 103:// 	
	
						break;

				
					case 109://节日
					case 110://薄荷糖
					case 111://万圣节 	
						Move_Pre();
						rgb_value_sync(); 
						wlt_ms_delay(magic_rate*0.5+8);
						break;


					case 112://DISCO
					
						break;


						
						}
					}
				break;
				

			case CUSTOME_MODE:
			{

				haoyida_234_mode_deal(sg_light_ctrl_data.custome_unit);
				
			}
			break;
			case  MUSIC_MODE: //5
			{

	          //  switch (local_music_mode)
	        	switch (sg_light_ctrl_data.musicunit-1)
	            {     
		            case 0:
						
		                iotalink_music_process_0_0();
		                break;
		            case 1:
						
						 iotalink_music_process_0_1();			
				
		                break;		         
					case 2:
								
						iotalink_music_process_0_2();
		                break;
						
		            case 3:
		                iotalink_music_process_1();
		                break;
		            case 4:
		                iotalink_music_process_2();
		                break;
		            case 5:
						iotalink_music_process_3();
		                break;
		            case 6:
		                iotalink_music_process_2();
		                break;
		            case 7:
						iotalink_music_process_3();
		                break;	
					default:
						break;
			
          	 	 }		

			 }
			break;

			default :
				break;

			
			}
		}
		else 
		{

			rgb_colorful_buffer_clean();
			rgb_value_sync();
			wlt_led_pwm_set_duty(0,0); 
			wlt_ms_delay(100);

		}
		osDelay(MS_TO_TICKS(50));
	}
}


//int iotalink_magic_init(light_color_mode_e light_color_mode)
int iotalink_magic_init(void)
{
	u8 ret =0;
		//ws_light_color_mode = light_color_mode;
	//	 xTaskCreate(iotalink_magic_lantern_process, "led_task", 1024*2, NULL, configMAX_PRIORITIES-1,, NULL);//configMAX_PRIORITIES 8

		// scm_adc_reset();
		
	osThreadAttr_t attr = {
		.name 		= "iotalink_magic_task",
		.stack_size = 1024 * 4,
		.priority 	= osPriorityNormal,    //osPriorityNormal  = 24, osPriorityRealtime = 48,      ,//osPriorityLowcon
	};
	/* run the demo in a new thread to allow further CLI */
	if (osThreadNew(iotalink_magic_lantern_process, NULL, &attr) == NULL) 
	{
		printf("Ayla application start failed\n");
	}
	return ret;
}



#define CR_MAX(x,y,z) x > y ? (x > z ? x : z) : (y > z ? y : z) 
#define CR_MIN(x,y,z) x < y ? (x < z ? x : z) : (y < z ? y : z)

//RGB 转HSV 
void rgb_to_hsv(unsigned char R, unsigned char G, unsigned char B, unsigned short *H, unsigned char *S, unsigned char *V)
{
    float  max = CR_MAX(R, G, B);
    float  min = CR_MIN(R, G, B);
    float  delta = 0;

    float hsv_h, hsv_s, hsv_v;
    do {


        hsv_v = max / 2.55f;

        delta = max - min;

        if (max != 0)
        {
            hsv_s = (delta * 100) / max;
        }
        else
        {
            hsv_s = 0;
            hsv_h = 0;

            break;
        }
        if (R == max)
        {
            hsv_h = (G - B) / delta;
        }
        else if (G == max)
        {
            hsv_h = 2 + (B - R) / delta;
        }
        else
        {
            hsv_h = 4 + (R - G) / delta;
        }

        hsv_h *= 60;
        if (hsv_h < 0)
        {
            hsv_h += 360;
        }
    } while (0);

    *H = (unsigned short)hsv_h;
    *S = (unsigned short)hsv_s;
    *V= (unsigned short)hsv_v;
}

/**
  * HSV（360,100,100） 转 RGB(0~255)
  * @paRam[out] R   指向RGB模型 - R的数据指针
  * @paRam[out] G   指向RGB模型 - G的数据指针
  * @paRam[out] B   指向RGB模型 - B的数据指针
  * @paRam[in]  h   HSV模型  -----------------  色调
  * @paRam[in]  s   HSV模型 ----------------饱和度
  * @paRam[in]  v   HSV模型 ----------------亮度
  */
void  hsv_to_rgb(unsigned char *R, unsigned char *G, unsigned char *B, unsigned short H, unsigned char S, unsigned char V)
{
	int i = 0;
	int rgb_max, rgb_min, rgb_adj;
	rgb_max = rgb_min = rgb_adj = 0;	
	rgb_max = 255 * V;
	rgb_min = rgb_max * (100 - S) / 100;	
	i = H / 60;
	int difs = H % 60;
	rgb_adj = (rgb_max - rgb_min) * difs / 60;	
	
	rgb_max /= 100;
	rgb_adj /= 100;
	rgb_min /= 100;	
	switch (i)
	{
	case 6:
	case 0:
		*R = (unsigned char)rgb_max;
		*G = (unsigned char)(rgb_min + rgb_adj);
		*B = (unsigned char)rgb_min;
		break;
	case 1:
		*R = (unsigned char)(rgb_max - rgb_adj);
		*G = (unsigned char)rgb_max;
		*B = (unsigned char)rgb_min;
		break;
	case 2:
		*R = (unsigned char)rgb_min;
		*G = (unsigned char)rgb_max;
		*B = (unsigned char)(rgb_min + rgb_adj);
		break;
	case 3:
		*R = (unsigned char)rgb_min;
		*G = (unsigned char)(rgb_max - rgb_adj);
		*B = (unsigned char)rgb_max;
		break;
	case 4:
		*R = (unsigned char)(rgb_min + rgb_adj);
		*G = (unsigned char)rgb_min;
		*B = (unsigned char)rgb_max;
		break;
	default: // case 5:
		*R = (unsigned char)rgb_max;
		*G = (unsigned char)rgb_min;
		*B = (unsigned char)(rgb_max - rgb_adj);
		break;
	}
}
