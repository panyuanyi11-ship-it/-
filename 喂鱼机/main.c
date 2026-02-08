#include <AI8G.H>
#include "intrins.h"

#define MAIN_Fosc 35000000L

// 引脚定义
sbit KEY_SWITCH   = P1^0; 
sbit KEY_START    = P1^1; 
sbit KEY_MODE     = P1^6; 
sbit move1        = P1^7; 
sbit LED_RUN      = P5^4; 
sbit LED_12H      = P5^5; 
sbit LED_24H      = P3^7; 

// 变量定义
volatile unsigned int num = 0;
volatile unsigned int DJ1 = 4;       
volatile unsigned long ms_count = 0; 
unsigned long target_ms = 24L * 3600L * 1000L; 
unsigned char active_mode = 24; 
bit auto_enabled = 0; 
bit is_acting = 0; 

void Delay_ms(unsigned int ms) {
    unsigned int i;
    while(ms--) { for(i=0; i<4500; i++); }
}

// 更新显示函数：这是让灯亮起的关键
void Update_Display() {
    if (!auto_enabled) {
        LED_12H = 1; LED_24H = 1; LED_RUN = 1; // 熄灭所有灯
    } else {
        LED_RUN = 0; // 开启即亮运行灯
        if (active_mode == 12) { LED_12H = 0; LED_24H = 1; }
        else { LED_12H = 1; LED_24H = 0; }
    }
}

// 核心动作：必须确保执行完返回 0
void Servo_Action_Full_Cycle() {
    unsigned int i;
    is_acting = 1;      
    
    // 1. 平滑移动到 180 (DJ1 从 4 逐渐增加到 28)
    for(i = DJ1; i <= 28; i++) {
        DJ1 = i;
        Delay_ms(25);
    }
    
    // 2. 停留 3 秒
    Delay_ms(3000);     
    
    // 3. 平滑返回 0 (DJ1 逐渐减小到 4)
    for(i = DJ1; i >= 4; i--) {
        DJ1 = i;
        Delay_ms(25);
    }
    
    DJ1 = 4; // 强制最终归位
    is_acting = 0;      
}

void Timer_Init() {
    AUXR &= 0x7F; TMOD &= 0xF0; // Timer 0: PWM
    TL0 = 0x1C; TH0 = 0xFF; 
    TR0 = 1; ET0 = 1; 

    AUXR &= 0xBF; TMOD &= 0x0F; // Timer 1: Timing
    TL1 = 0x9C; TH1 = 0xF4; 
    TR1 = 1; ET1 = 1;
    EA = 1;
}

void main() {
    // 1. 端口模式配置（非常重要，解决按键不亮、不灵的问题）
    P_SW2 |= 0x80;
    
    // P1.0, P1.1, P1.6 设为准双向 (M1=0, M0=0)
    P1M1 &= ~0x43; P1M0 &= ~0x43; 
    // P1.7 (舵机信号) 设为推挽输出 (M1=0, M0=1)
    P1M1 &= ~0x80; P1M0 |= 0x80; 
    // P3.7, P5.4, P5.5 (LED) 设为推挽输出
    P3M1 &= ~0x80; P3M0 |= 0x80;
    P5M1 &= ~0x30; P5M0 |= 0x30;
    
    P_SW2 &= 0x7F;

    Timer_Init();

    // 2. 开机灯光自检
    LED_RUN = 0; Delay_ms(300); LED_RUN = 1;
    LED_12H = 0; Delay_ms(300); LED_12H = 1;
    LED_24H = 0; Delay_ms(300); LED_24H = 1;

    // 3. 初始复位
    DJ1 = 4;
    Update_Display(); 

    while(1) {
        // 总开关 P1.0
        if (KEY_SWITCH == 0) { 
            Delay_ms(20);
            if (KEY_SWITCH == 0) {
                auto_enabled = !auto_enabled;
                ms_count = 0; 
                Update_Display(); // 这里会触发灯亮
                while(KEY_SWITCH == 0); 
            }
        }

        // 模式切换 P1.6
        if (auto_enabled && KEY_MODE == 0) { 
            Delay_ms(20); 
            if (KEY_MODE == 0) { 
                if (active_mode == 24) { active_mode = 12; target_ms = 12L * 3600L * 1000L; }
                else { active_mode = 24; target_ms = 24L * 3600L * 1000L; }
                Update_Display(); // 这里切换 12H/24H 灯
                while (KEY_MODE == 0);
            }
        }

        // 手动喂食 P1.1
        if (KEY_START == 0) { 
            Delay_ms(20);
            if (KEY_START == 0) {
                if(!is_acting) {
                    Servo_Action_Full_Cycle(); // 执行 0-180-0
                    ms_count = 0; 
                }
                while(KEY_START == 0); 
            }
        }

        // 自动触发
        if (auto_enabled && !is_acting && (ms_count >= target_ms)) {
            Servo_Action_Full_Cycle();
            ms_count = 0; 
        }
    }
}

void Timer0_Isr() interrupt 1 {
    move1 = (num < DJ1); 
    num++;
    if(num >= 200) num = 0; 
}

void Timer1_Isr() interrupt 3 {
    if (auto_enabled) ms_count++;
}