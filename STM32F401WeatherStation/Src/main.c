#include <stdint.h>
#define REG32(a) (*(volatile uint32_t *)(a))
/*========================================================
  RCC REGISTERS
========================================================*/
#define RCC_CR        REG32(0x40023800UL)
#define RCC_CFGR      REG32(0x40023808UL)
#define RCC_APB1RSTR  REG32(0x40023820UL)
#define RCC_AHB1ENR   REG32(0x40023830UL)
#define RCC_APB1ENR   REG32(0x40023840UL)
#define RCC_CSR       REG32(0x40023874UL)
/*========================================================
  GPIOA REGISTERS
========================================================*/
#define GPIOA_MODER   REG32(0x40020000UL)
#define GPIOA_OTYPER  REG32(0x40020004UL)
#define GPIOA_PUPDR   REG32(0x4002000CUL)
#define GPIOA_IDR     REG32(0x40020010UL)
#define GPIOA_BSRR    REG32(0x40020018UL)
#define GPIOA_AFRL    REG32(0x40020020UL)
/*========================================================
  TIM2 REGISTERS
========================================================*/
#define TIM2_CR1      REG32(0x40000000UL)
#define TIM2_SR       REG32(0x40000010UL)
#define TIM2_EGR      REG32(0x40000014UL)
#define TIM2_CNT      REG32(0x40000024UL)
#define TIM2_PSC      REG32(0x40000028UL)
#define TIM2_ARR      REG32(0x4000002CUL)
/*========================================================
  USART2 REGISTERS
========================================================*/
#define USART2_SR     REG32(0x40004400UL)
#define USART2_DR     REG32(0x40004404UL)
#define USART2_BRR    REG32(0x40004408UL)
#define USART2_CR1    REG32(0x4000440CUL)
#define USART2_CR2    REG32(0x40004410UL)
#define USART2_CR3    REG32(0x40004414UL)
/*========================================================
  WATCHDOG AND FLASH REGISTERS
========================================================*/
#define IWDG_KR       REG32(0x40003000UL)
#define FLASH_OPTCR   REG32(0x40023C14UL)
/*========================================================
  GLOBAL VARIABLES
========================================================*/
volatile uint32_t boot_stage = 0U;
volatile uint32_t reset_flags = 0U;
volatile uint32_t dht_status = 99U;
volatile uint32_t read_count = 0U;
volatile uint32_t error_count = 0U;
volatile int32_t temperature_x10 = 0;
volatile uint32_t humidity_x10 = 0U;
/*========================================================
  WATCHDOG REFRESH
========================================================*/
static inline void watchdog_refresh(void)
{
    IWDG_KR = 0xAAAAU;
}
/*========================================================
  SYSTEM INITIALIZATION
========================================================*/
void SystemInit(void)
{
    watchdog_refresh();
    /* Enable floating-point unit */
    REG32(0xE000ED88UL) |= (15U << 20);
    /* Vector table address */
    REG32(0xE000ED08UL) = 0x08000000UL;
    __asm volatile ("dsb" ::: "memory");
    __asm volatile ("isb" ::: "memory");
}
/*========================================================
  SYSTEM CLOCK - 16 MHz
========================================================*/
static void clock_init(void)
{
    /* Enable HSI */
    RCC_CR |= (1U << 0);
    /* Wait for HSI ready */
    while ((RCC_CR & (1U << 1)) == 0U)
    {
    }
    /* Select HSI */
    RCC_CFGR &= ~3U;
    /* Wait for clock switching */
    while ((RCC_CFGR & (3U << 2)) != 0U)
    {
    }
    /* AHB prescaler */
    RCC_CFGR &= ~(15U << 4);
    /* APB1 prescaler */
    RCC_CFGR &= ~(7U << 10);
    /* APB2 prescaler */
    RCC_CFGR &= ~(7U << 13);
}
/*========================================================
  GPIO INITIALIZATION
========================================================*/
static void gpio_init(void)
{
    /* Enable GPIOA */
    RCC_AHB1ENR |= (1U << 0);
    (void)RCC_AHB1ENR;
    /* PA1 - DHT22 DATA */
    GPIOA_BSRR = (1U << 1);
    /* Open-drain */
    GPIOA_OTYPER |= (1U << 1);
    /* 5 V DHT22: external pull-up to sensor VCC only. */
    GPIOA_PUPDR &= ~(3U << 2);

    /* Output mode */
    GPIOA_MODER &= ~(3U << 2);
    GPIOA_MODER |=  (1U << 2);
    /* PA5 - Green LED */
    GPIOA_BSRR = (1U << 21);
    GPIOA_OTYPER &= ~(1U << 5);
    GPIOA_PUPDR &= ~(3U << 10);
    GPIOA_MODER &= ~(3U << 10);
    GPIOA_MODER |=  (1U << 10);
}
/*========================================================
  LED FUNCTIONS
========================================================*/
static void LED_ON(void)
{
    GPIOA_BSRR = (1U << 5);
}
static void LED_OFF(void)
{
    GPIOA_BSRR = (1U << 21);
}
/*========================================================
  TIM2 INITIALIZATION
  Input clock = 16 MHz
  Prescaler   = 15
  Timer clock = 1 MHz
  Resolution  = 1 microsecond
========================================================*/
static void timing_init(void)
{
    /* Enable TIM2 */
    RCC_APB1ENR |= (1U << 0);
    (void)RCC_APB1ENR;
    /* Reset TIM2 */
    RCC_APB1RSTR |=  (1U << 0);
    RCC_APB1RSTR &= ~(1U << 0);
    /* Stop timer */
    TIM2_CR1 = 0U;
    /* Set prescaler */
    TIM2_PSC = 15U;
    /* Maximum counter value */
    TIM2_ARR = 0xFFFFFFFFU;
    /* Generate update event */
    TIM2_EGR = 1U;
    /* Clear status */
    TIM2_SR = 0U;
    /* Reset counter */
    TIM2_CNT = 0U;
    /* Start timer */
    TIM2_CR1 = 1U;
}
/*========================================================
  MICROSECOND DELAY
========================================================*/
static void delay_us(uint32_t us)
{
    uint32_t start = TIM2_CNT;
    while ((uint32_t)(TIM2_CNT - start) < us)
    {
    }
}
/*========================================================
  UPDATED MILLISECOND DELAY WITH WATCHDOG REFRESH
========================================================*/
static void delay_ms(uint32_t ms)
{
    while (ms != 0U)
    {
        watchdog_refresh();
        uint32_t interval =
            (ms > 10U) ? 10U : ms;
        uint32_t start = TIM2_CNT;
        uint32_t duration = interval * 1000U;
        while ((uint32_t)(TIM2_CNT - start) < duration)
        {
        }
        ms -= interval;
    }
}
/*========================================================
  USART2 INITIALIZATION
  TX = PA2
  RX = PA3
  Baud rate = 115200
========================================================*/
static void uart_init(void)
{
    /* Enable USART2 */
    RCC_APB1ENR |= (1U << 17);
    (void)RCC_APB1ENR;
    /* Reset USART2 */
    RCC_APB1RSTR |=  (1U << 17);
    RCC_APB1RSTR &= ~(1U << 17);
    /* Alternate function mode */
    GPIOA_MODER &= ~((3U << 4) |
                     (3U << 6));
    GPIOA_MODER |= ((2U << 4) |
                    (2U << 6));
    /* AF7 - USART2 */
    GPIOA_AFRL &= ~((15U << 8) |
                    (15U << 12));
    GPIOA_AFRL |= ((7U << 8) |
                   (7U << 12));
    /* Push-pull */
    GPIOA_OTYPER &= ~((1U << 2) |
                      (1U << 3));
    GPIOA_PUPDR &= ~((3U << 4) |
                     (3U << 6));
    USART2_CR1 = 0U;
    USART2_CR2 = 0U;
    USART2_CR3 = 0U;
    /* 16 MHz / 115200 */
    USART2_BRR = 139U;
    /* Enable UART, TX and RX */
    USART2_CR1 = (1U << 13) |
                 (1U << 3)  |
                 (1U << 2);
}
/*========================================================
  UART CHARACTER TRANSMISSION
========================================================*/
static void uart_char(char c)
{
    uint32_t t=TIM2_CNT;
    while ((USART2_SR & (1U << 7)) == 0U)
    {
        if (TIM2_CNT-t > 1000U) return;
    }
    USART2_DR = (uint8_t)c;
}
/*========================================================
  UART STRING TRANSMISSION
========================================================*/
static void uart_text(const char *text)
{
    watchdog_refresh();
    while (*text != '\0')
    {
        uart_char(*text);
        text++;
    }
}
/*========================================================
  UART INTEGER TRANSMISSION
========================================================*/
static void uart_unsigned(uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;
    do
    {
        digits[count++] =
            (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count != 0U)
    {
        uart_char(digits[--count]);
    }
}
/*========================================================
  UART DECIMAL TRANSMISSION
========================================================*/
static void uart_tenths(int32_t value)
{
    uint32_t magnitude;
    if (value < 0)
    {
        uart_char('-');
        magnitude = 0U - (uint32_t)value;
    }
    else
    {
        magnitude = (uint32_t)value;
    }
    uart_unsigned(magnitude / 10U);
    uart_char('.');
    uart_char((char)('0' + magnitude % 10U));
}
/*========================================================
  DHT22 WAIT FOR PIN LEVEL
========================================================*/
static int wait_level(uint32_t level,
                      uint32_t timeout_us)
{
    uint32_t start = TIM2_CNT;
    while (((GPIOA_IDR >> 1) & 1U) != level)
    {
        if ((uint32_t)(TIM2_CNT - start)
            >= timeout_us)
        {
            return 0;
        }
    }
    return 1;
}
/*========================================================
  DHT22 SENSOR READING
========================================================*/
static uint32_t dht22_read(void)
{
    uint8_t data[5] = {0};
    watchdog_refresh();
    /* Release DATA line */
    GPIOA_BSRR = (1U << 1);
    if (!wait_level(1U, 200U))
    {
        return 4U;
    }
    /* Start signal LOW for 2 ms */
    GPIOA_BSRR = (1U << 17);
    delay_us(2000U);
    /* Release DATA line */
    GPIOA_BSRR = (1U << 1);
    /* Check DATA line rises */
    if (!wait_level(1U, 20U))
    {
        return 4U;
    }
    /* Sensor response LOW */
    if (!wait_level(0U, 150U))
    {
        return 1U;
    }
    /* Sensor response HIGH */
    if (!wait_level(1U, 150U))
    {
        return 1U;
    }
    /* First data bit */
    if (!wait_level(0U, 150U))
    {
        return 1U;
    }
    /* Read 40 bits */
    for (uint32_t bit = 0U; bit < 40U; bit++)
    {
        if (!wait_level(1U, 120U))
        {
            return 2U;
        }
        uint32_t start = TIM2_CNT;
        if (!wait_level(0U, 120U))
        {
            return 2U;
        }
        uint32_t pulse_us =
            (uint32_t)(TIM2_CNT - start);
        if (bit == 19U) watchdog_refresh();
        data[bit / 8U] <<= 1;
        if (pulse_us > 50U)
        {
            data[bit / 8U] |= 1U;
        }
    }
    /* Calculate checksum */
    uint8_t checksum =
        (uint8_t)(data[0] +
                  data[1] +
                  data[2] +
                  data[3]);
    if (checksum != data[4])
    {
        return 3U;
    }
    /* Humidity calculation */
    humidity_x10 =
        ((uint32_t)data[0] << 8) |
        data[1];
    /* Temperature calculation */
    int32_t temperature =
        (int32_t)(((uint32_t)
        (data[2] & 0x7FU) << 8) |
        data[3]);
    /* Negative temperature */
    if ((data[2] & 0x80U) != 0U)
    {
        temperature = -temperature;
    }
    temperature_x10 = temperature;
    return 0U;
}
/*========================================================
  DISPLAY WATCHDOG INFORMATION
========================================================*/
static void display_watchdog_status(void)
{
    if ((FLASH_OPTCR & (1U << 5)) != 0U)
    {
        uart_text("Watchdog mode: SOFTWARE\r\n");
    }
    else
    {
        uart_text("Watchdog mode: HARDWARE\r\n");
    }
    if ((reset_flags & (1U << 29)) != 0U)
    {
        uart_text("Watchdog reset recorded: YES\r\n");
    }
    else
    {
        uart_text("Watchdog reset recorded: NO\r\n");
    }
}
/*========================================================
  RTC DRIVER
========================================================*/
/* Grove I2C on PB8/PB9. Alternate A5/A4 on PC0/PC1.
   Open drain. External module pull-ups to 5 V. PC7 stays with the TM1637. */
#define RTC_ADDR 0x68U
#define C_MODE REG32(0x40020800UL)
#define C_TYPE REG32(0x40020804UL)
#define C_PULL REG32(0x4002080CUL)
#define C_IN REG32(0x40020810UL)
#define C_SET REG32(0x40020818UL)
static const char *bus_error="No response";
static volatile unsigned rtc_alt;
static unsigned rtc_found;
#define RTC_SET REG32(rtc_alt ? 0x40020818UL : 0x40020418UL)
#define RTC_IN REG32(rtc_alt ? 0x40020810UL : 0x40020410UL)
#define SCL (rtc_alt ? 1U : 256U)
#define SDA (rtc_alt ? 2U : 512U)
static void shield_init(void)
{
    RCC_AHB1ENR |= 6U;
    (void)RCC_AHB1ENR;
    REG32(0x40020418UL)=0x300U;
    REG32(0x40020404UL)|=0x300U;
    REG32(0x4002040CUL)&=~0xf0000U;
    REG32(0x40020400UL)=(REG32(0x40020400UL)&~0xf0000U)|0x50000U;
    C_SET=3U;
    C_TYPE|=3U;
    C_PULL&=~15U;
    C_MODE=(C_MODE&~15U)|5U;
}
static void data_bit(unsigned high)
{
    RTC_SET = high ? SDA : (SDA << 16);
    delay_us(5);
}
static int clock_high(void)
{
    uint32_t t = TIM2_CNT;
    RTC_SET = SCL;
    while (!(RTC_IN & SCL)) {
        if (TIM2_CNT-t >= 500U) {
            bus_error="SCL held low";
            return 0;
        }
    }
    delay_us(5);
    return 1;
}
static void clock_low(void)
{
    RTC_SET = SCL << 16;
    delay_us(2);
}
static int start_condition(void)
{
    data_bit(1);
    if (!clock_high()) return 0;
    if (!(RTC_IN & SDA)) {
        bus_error="SDA held low";
        return 0;
    }
    data_bit(0);
    clock_low();
    return 1;
}
static int send_byte(unsigned x)
{
    watchdog_refresh();
    for (unsigned mask=128; mask; mask>>=1) {
        data_bit(x & mask);
        if (!clock_high()) return 0;
        clock_low();
    }
    data_bit(1);
    if (!clock_high()) return 0;
    int ack = !(RTC_IN & SDA);
    clock_low();
    if (!ack) bus_error="NACK";
    return ack;
}
static int receive_byte(uint8_t *out, int last)
{
    watchdog_refresh();
    unsigned x=0;
    data_bit(1);
    for (int bit=0; bit<8; bit++) {
        if (!clock_high()) return 0;
        x=(x<<1) | !!(RTC_IN & SDA);
        clock_low();
        delay_us(5);
    }
    data_bit(last); /* ACK all but the final byte */
    if (!clock_high()) return 0;
    clock_low();
    data_bit(1);
    *out=(uint8_t)x;
    return 1;
}
static int soft_transfer(uint8_t r[7], int write)
{
    int ok=start_condition() && send_byte(RTC_ADDR<<1) && send_byte(0);
    if (ok && !write)
        ok=start_condition() && send_byte((RTC_ADDR<<1)|1);
    for (int i=0; ok && i<7; i++)
        ok=write ? send_byte(r[i]) : receive_byte(&r[i], i==6);
    /* STOP, even after NACK. Release both lines after timeouts. */
    clock_low();
    data_bit(0);
    if (!clock_high()) ok=0;
    data_bit(1);
    return ok;
}
/* A reset in mid-byte may leave the RTC holding SDA low. Give it
 * up to nine clocks, then generate STOP. Never drive a stuck line high. */
static int bus_ready(void)
{
    data_bit(1);
    if (!clock_high()) return 0;
    if (RTC_IN & SDA) return 1;
    for (unsigned i=0; i<9 && !(RTC_IN&SDA); ++i) {
        clock_low();
        delay_us(5);
        if (!clock_high()) return 0;
    }
    clock_low();
    data_bit(0);
    int ok=clock_high();
    data_bit(1);
    if (!ok) return 0;
    if (!(RTC_IN&SDA)) {
        bus_error="SDA held low after recovery";
        return 0;
    }
    return 1;
}
static int transfer(uint8_t r[7], int write)
{
    /* Only write on a bus where a read succeeded. Never retry a
       partially completed clock write on a different bus. */
    if(write && !rtc_found) return 0;
    unsigned first=rtc_found?rtc_alt:0U;
    for(unsigned i=0;i<(write?1U:2U);i++){
        rtc_alt=first^i;
        watchdog_refresh();
        bus_error="No response";
        if(bus_ready() && soft_transfer(r,write)){
            watchdog_refresh();
            if(!rtc_found || i)
                uart_text(rtc_alt ? "RTC found: PC0 SCL, PC1 SDA (A5/A4)\r\n"
                                  : "RTC found: PB8 SCL, PB9 SDA (D15/D14)\r\n");
            rtc_found=1;
            return 1;
        }
        uart_text(rtc_alt?"RTC PC0/PC1: ":"RTC PB8/PB9: ");
        uart_text(bus_error); uart_text("\r\n");
    }
    rtc_found=0;
    return 0;
}
typedef struct { int y,m,d,h,min,s; } Date;
static int valid(Date a)
{
    static const int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    return a.y>=2000 && a.y<=2099 && a.m>=1 && a.m<=12 &&
           a.d>=1 && a.d<=days[a.m]+(a.m==2 && a.y%4==0) &&
           a.h>=0 && a.h<24 && a.min>=0 && a.min<60 && a.s>=0 && a.s<60;
}
static int weekday(Date a)
{
    static const int offsets[]={0,3,2,5,0,3,5,1,4,6,2,4};
    int y=a.y-(a.m<3);
    return (y+y/4-y/100+y/400+offsets[a.m-1]+a.d)%7;
}
static int bcd(int x) { return x/10*16+x%10; }
static int decimal(int x)
{
    return (x&15)>9 || x>0x99 ? -1 : (x>>4)*10+(x&15);
}
static int decode(const uint8_t *r, Date *a)
{
    int h=decimal(r[2]&63);
    if (r[2]&128) return 0;
    if (r[2]&64) {          /* Existing 12-hour clock */
        h=decimal(r[2]&31);
        if (h<1 || h>12) return 0;
        h=h%12+((r[2]&32)?12:0);
    }
    *a=(Date){2000+decimal(r[6]),decimal(r[5]),decimal(r[4]),
              h,decimal(r[1]),decimal(r[0])};
    return valid(*a);
}
static void two(int x)
{
    uart_char('0'+x/10);
    uart_char('0'+x%10);
}
/* Grove D8. Yellow CLK PA9, white DIO PC7. 5 V module with external pull-ups.
   Open drain outputs release the lines on HIGH. */
#define TM_CLK (1U<<9)
#define TM_DIO (1U<<7)
volatile uint32_t tm_ack_errors;
static int clock_ok;
static Date clock_sample;
static const uint8_t digit[10]={0x3f,6,0x5b,0x4f,0x66,0x6d,0x7d,7,0x7f,0x6f};
static void tm_clk(int high){
    GPIOA_BSRR=high?TM_CLK:TM_CLK<<16;
    delay_us(10);
}
static void tm_dio(int high){
    C_SET=high?TM_DIO:TM_DIO<<16;
    delay_us(10);
}
static void tm_init(void){
    GPIOA_BSRR=TM_CLK;
    C_SET=TM_DIO;
    GPIOA_OTYPER|=TM_CLK;
    C_TYPE|=TM_DIO;
    GPIOA_PUPDR &= ~(3U<<18);
    C_PULL &= ~(3U<<14);
    GPIOA_MODER=(GPIOA_MODER&~(3U<<18))|(1U<<18);
    C_MODE=(C_MODE&~(3U<<14))|(1U<<14);
    delay_ms(20);
}
static int tm_packet(const uint8_t *data,unsigned count){
    int ok=1;
    tm_dio(1);tm_clk(1);tm_dio(0);tm_clk(0);
    for(unsigned i=0;i<count;i++){
        for(unsigned k=0;k<8;k++){
            tm_dio((data[i]>>k)&1U);
            tm_clk(1);tm_clk(0);
        }
        tm_dio(1);tm_clk(1);
        if(C_IN&TM_DIO)ok=0;
        tm_clk(0);
    }
    tm_dio(0);tm_clk(1);tm_dio(1);
    return ok;
}
static void display(uint8_t a,uint8_t b,uint8_t c,uint8_t d){
    const uint8_t mode=0x40,brightness=0x8a;
    const uint8_t frame[]={0xc0,a,b,c,d};
    watchdog_refresh();
    int ok=tm_packet(&mode,1);
    ok &= tm_packet(frame,5);
    ok &= tm_packet(&brightness,1);
    if(!ok && ++tm_ack_errors==1)
        uart_text("TM1637 no ACK. Check D8, CLK, DIO and power.\r\n");
    watchdog_refresh();
}
static unsigned hour12(unsigned h){return h%12U ? h%12U : 12U;}
static void time_page(void){
    if(!clock_ok){display(0x40,0xc0,0x40,0x40);return;}
    unsigned h=hour12(clock_sample.h),m=clock_sample.min;
    display(digit[h/10],digit[h%10]|0x80,digit[m/10],digit[m%10]);
}
static void sensor_page(int humidity){
    if(dht_status){display(0x40,0x40,0x40,humidity?0x76:0x39);return;}
    int x=humidity?(int)humidity_x10:temperature_x10;
    int neg=x<0;
    unsigned v=((unsigned)(neg?-x:x)+5U)/10U;
    if(humidity){
        if(v>100){display(0x40,0x40,0x40,0x76);return;}
        display(v==100?digit[1]:0,v>=10?digit[(v/10)%10]:0,digit[v%10],0x76);
    }else if(v>99)display(0x40,0x40,0x40,0x39);
    else if(neg && v)display(0x40,v>=10?digit[v/10]:0,digit[v%10],0x39);
    else display(v>=10?digit[v/10]:0,digit[v%10],0x63,0x39);
}

static void show_clock(void)
{
    static const char *names[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
    uint8_t r[7];
    Date a;
    clock_ok=0;
    if (!transfer(r,0)) return;
    watchdog_refresh();
    if ((r[0]&128) || !decode(r,&a)) {
        uart_text("RTC stopped or invalid. Send SET YYYY-MM-DD HH:MM:SS\r\n");
        return;
    }
    watchdog_refresh();
    clock_sample=a;clock_ok=1;
    uart_text("RTC: ");
    uart_unsigned(a.y); uart_char('-'); two(a.m); uart_char('-'); two(a.d);
    uart_char(' '); uart_text(names[weekday(a)]); uart_char(' ');
    two(a.h); uart_char(':'); two(a.min); uart_char(':'); two(a.s);
    uart_text("\r\n");
}
/* USART2 command, local time. Never write the clock automatically. */
static int pair(const char *p) { return 10*(p[0]-'0')+p[1]-'0'; }
static void set_clock(const char *p)
{
    const char *mask="SET ####-##-## ##:##:##";
    for (int i=0; mask[i]; ++i) {
        if (mask[i]=='#' ? (p[i]<'0'||p[i]>'9') : p[i]!=mask[i]) goto bad;
    }
    Date a={100*pair(p+4)+pair(p+6),pair(p+9),pair(p+12),
            pair(p+15),pair(p+18),pair(p+21)};
    if (!valid(a)) goto bad;
    uint8_t r[]={bcd(a.s),bcd(a.min),bcd(a.h),weekday(a)+1,
                 bcd(a.d),bcd(a.m),bcd(a.y-2000)};
    if (transfer(r,1)) show_clock();
    else uart_text("SET failed. Check RTC and retry.\r\n");
    return;
bad:
    uart_text("Invalid date. Use SET YYYY-MM-DD HH:MM:SS (2000-2099)\r\n");
}
/* Poll during idle time only so serial traffic cannot disturb DHT timing. */
static void idle_ms(unsigned ms)
{
    static char line[24];
    static unsigned n;
    uint32_t start=TIM2_CNT, fed=start;
    watchdog_refresh();
    while (TIM2_CNT-start < ms*1000U) {
        if (TIM2_CNT-fed>=10000U) {
            watchdog_refresh();
            fed=TIM2_CNT;
        }
        unsigned sr=USART2_SR;
        if (sr & 0x2FU) {
            char c=(char)USART2_DR;
            if (sr & 15U) n=24;
            if (c=='\r'||c=='\n') {
                if (n==23) set_clock(line);
                else if (n) uart_text("Retry SET YYYY-MM-DD HH:MM:SS\r\n");
                n=0;
            } else if (n<24) line[n++]=c;
        }
    }
}
void HardFault_Handler(void)
{
    /* Inspect SCB fault registers in the debugger. Allow IWDG recovery. */
    for (;;) { __asm volatile ("nop"); }
}
/* Register readback only. This cannot measure external voltages. */
static void check_pin(const char *label, uintptr_t base, unsigned pin)
{
    unsigned shift = 2U * pin;
    unsigned ok = ((REG32(base) >> shift) & 3U) == 1U &&
                  ((REG32(base+4U) >> pin) & 1U) &&
                  ((REG32(base+12U) >> shift) & 3U) == 0U &&
                  ((REG32(base+20U) >> pin) & 1U);
    uart_text(label);
    uart_text(ok ? " OD/no pull, released" : " CONFIG ERROR");
    uart_text((REG32(base+16U) & (1U<<pin)) ? " HIGH\r\n" : " LOW\r\n");
}
int main(void)
{
    watchdog_refresh();
    /* Save previous reset information */
    reset_flags = RCC_CSR;
    /* Clear accumulated reset flags */
    RCC_CSR |= (1U << 24);
    boot_stage = 1U;
    clock_init();
    watchdog_refresh();
    /* Standalone polling application */
    __asm volatile ("cpsid i" ::: "memory");
    shield_init();
    gpio_init();
    uart_init();
    timing_init();
    tm_init();
    display(0x7f,0xff,0x7f,0x7f);
    boot_stage = 2U;
    watchdog_refresh();
    uart_text("\r\n");
    uart_text("================================\r\n");
    uart_text(" STM32F401RE WEATHER STATION\r\n");
    uart_text("================================\r\n");
    watchdog_refresh();
    uart_text("System clock: 16 MHz\r\n");
    uart_text("USART2: 115200 baud\r\n");
    uart_text("DHT22 DATA: PA1\r\n");
    watchdog_refresh(); uart_text("TIM2 initialized\r\n");
    watchdog_refresh();
    display_watchdog_status();
    watchdog_refresh();
    uart_text("RCC_CSR: 0x");
    for (int i=28; i>=0; i-=4)
        uart_char("0123456789ABCDEF"[(reset_flags>>i)&15U]);
    if (reset_flags & (1U<<30)) uart_text(" WWDG reset");
    watchdog_refresh();
    uart_text("\r\nGrove RTC auto-detect 0x68. Send SET YYYY-MM-DD HH:MM:SS after reading.\r\n");
    watchdog_refresh();
    boot_stage = 3U;
    watchdog_refresh();
    uart_text("Waiting 3 seconds...\r\n");
    /* Startup countdown */
    uart_text("3\r\n");
    LED_ON();
    delay_ms(1000U);
    display(0x40,0x40,0x40,0x40);
    uart_text("2\r\n");
    LED_OFF();
    delay_ms(1000U);
    uart_text("1\r\n");
    LED_ON();
    delay_ms(1000U);
    LED_OFF();
    uart_text("Initial delay completed\r\n");
    uart_text("Grove 5V GPIO check (idle levels)\r\n");
    check_pin("DHT PA1",0x40020000U,1);
    check_pin("CLK PA9",0x40020000U,9);
    check_pin("DIO PC7",0x40020800U,7);
    check_pin("SCL PB8",0x40020400U,8);
    check_pin("SDA PB9",0x40020400U,9);
    check_pin("Alt SCL PC0",0x40020800U,0);
    check_pin("Alt SDA PC1",0x40020800U,1);
    /* Continuous sensor reading */
    while (1)
    {
        watchdog_refresh();
        boot_stage = 4U;
        show_clock();
        uart_text("\r\nReading DHT22...\r\n");
        dht_status = dht22_read();
        watchdog_refresh();
        boot_stage = 5U;
        if (dht_status == 0U)
        {
            read_count++;
            uart_text("Reading number: ");
            uart_unsigned(read_count);
            uart_text("\r\n");
            uart_text("Temperature: ");
            uart_tenths(temperature_x10);
            uart_text(" C\r\n");
            watchdog_refresh();
            uart_text("Humidity: ");
            uart_tenths((int32_t)humidity_x10);
            uart_text(" %RH\r\n");
            uart_text("----------------------------\r\n");
        }
        else
        {
            error_count++;
            uart_text("DHT22 Error: ");
            uart_unsigned(dht_status);
            uart_text("\r\n");
            switch (dht_status)
            {
                case 1U:
                    uart_text(
                        "No sensor response\r\n");
                    break;
                case 2U:
                    uart_text(
                        "Sensor data timeout\r\n");
                    break;
                case 3U:
                    uart_text(
                        "Checksum mismatch\r\n");
                    break;
                case 4U:
                    uart_text(
                        "DATA line LOW or slow rise\r\n");
                    break;
                default:
                    uart_text(
                        "Unknown error\r\n");
                    break;
            }
            watchdog_refresh();
            uart_text("Total errors: ");
            uart_unsigned(error_count);
            uart_text("\r\n");
        }
        watchdog_refresh();
        LED_ON();
        time_page();
        idle_ms(1000U);
        LED_OFF();
        idle_ms(2000U);
        sensor_page(0);
        idle_ms(2000U);
        sensor_page(1);
        idle_ms(2000U);
    }
}
