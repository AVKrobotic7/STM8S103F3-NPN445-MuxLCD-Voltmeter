/*
 * main_dual_lcd.c
 * Додаткова версія (6 цифр): ДВА 3-розрядні РК-дисплеї NPN445 (1/4 duty, 1/2 bias) на STM8S103F3P6
 * Лівий дисплей (3 цифри): Напруга 0.00 - 3.40 В (AIN5 / PD5)
 * Правий дисплей (3 цифри): Відсотки 000 - 100% або код АЦП (0..999)
 *
 * ПРИМІТКА ПО ЗАЛІЗУ:
 * На піни PB4 та PB5 (Open-Drain у STM8S103F3) встановити підтягуючі резистори 4.7 кОм до +3.3V!
 */

#include "stm8s.h"
#include "stm8s_delay.h"

/* 16 кроків мультиплексування: 0..7 для Дисплея 1 (COM1..4), 8..15 для Дисплея 2 (COM5..8) */
uint8_t lcd_steps[16];
uint8_t current_step = 0;
uint32_t delay_timer;
uint16_t adc_value = 0;
uint16_t voltage = 0;
uint16_t percent = 0;

void GPIO_Config(void) {
    /* Сегменти SEG1..SEG6 (спільні для обох дисплеїв): PD3, PA3, PD2, PD4, PD6, PC7 */
    GPIOD->DDR |= 0x5C; GPIOD->CR1 |= 0x5C;
    GPIOA->DDR |= 0x08; GPIOA->CR1 |= 0x08;
    GPIOC->DDR |= 0x80; GPIOOC->CR1 |= 0x80;

    /* COM1..COM4 (Дисплей 1: PC3..PC6) -> спочатку у High-Z */
    GPIOC->DDR &= (uint8_t)(~0x78);

    /* COM5..COM8 (Дисплей 2: PB5, PB4, PA2, PA1) -> спочатку у High-Z */
    GPIOB->DDR &= (uint8_t)(~0x30);
    GPIOA->DDR &= (uint8_t)(~0x06);
}

uint8_t get_encoding(char c) {
    switch (c) {
        case 'L': return 0x38; case 'E': return 0x79; case 'S': return 0x6D;
        case 'H': return 0x76; case 'A': return 0x77; case 'V': return 0x3E;
        case 'P': return 0x73; case '.': return 0x80; case ' ': return 0x00;
        default:
            if (c >= '0' && c <= '9') {
                const uint8_t nums[] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
                return nums[c - '0'];
            }
            return 0x00;
    }
}

void WriteRawSegments(uint8_t mask) {
    if (mask & 0x01) GPIOD->ODR |= 0x08; else GPIOD->ODR &= (uint8_t)(~0x08); // S1: PD3
    if (mask & 0x02) GPIOA->ODR |= 0x08; else GPIOA->ODR &= (uint8_t)(~0x08); // S2: PA3
    if (mask & 0x04) GPIOD->ODR |= 0x04; else GPIOD->ODR &= (uint8_t)(~0x04); // S3: PD2
    if (mask & 0x08) GPIOD->ODR |= 0x10; else GPIOD->ODR &= (uint8_t)(~0x10); // S4: PD4
    if (mask & 0x10) GPIOD->ODR |= 0x40; else GPIOD->ODR &= (uint8_t)(~0x40); // S5: PD6
    if (mask & 0x20) GPIOC->ODR |= 0x80; else GPIOC->ODR &= (uint8_t)(~0x80); // S6: PC7
}

/* Розрахунок 8 кроків для одного 3-розрядного дисплея (offset = 0 для Дисплея 1, offset = 8 для Дисплея 2) */
static void BuildDisplaySteps(uint8_t offset, char c1, char c2, char c3, uint8_t dot_pos) {
    uint8_t enc[3], step, s_mask;
    enc[2] = get_encoding(c1);
    enc[1] = get_encoding(c2);
    enc[0] = get_encoding(c3);
    if (dot_pos == 2) enc[2] |= 0x80;

    for (step = 0; step < 8; step++) {
        s_mask = 0;
        switch (step) {
            case 0: case 1: // COM1/5: D
                if (enc[2] & 0x08) s_mask |= 0x02;
                if (enc[1] & 0x08) s_mask |= 0x08;
                if (enc[0] & 0x08) s_mask |= 0x20;
                break;
            case 2: case 3: // COM2/6: C, E
                if (enc[2] & 0x04) s_mask |= 0x01; if (enc[2] & 0x10) s_mask |= 0x02;
                if (enc[1] & 0x04) s_mask |= 0x04; if (enc[1] & 0x10) s_mask |= 0x08;
                if (enc[0] & 0x04) s_mask |= 0x10; if (enc[0] & 0x10) s_mask |= 0x20;
                break;
            case 4: case 5: // COM3/7: B, G
                if (enc[2] & 0x02) s_mask |= 0x01; if (enc[2] & 0x40) s_mask |= 0x02;
                if (enc[1] & 0x02) s_mask |= 0x04; if (enc[1] & 0x40) s_mask |= 0x08;
                if (enc[0] & 0x02) s_mask |= 0x10; if (enc[0] & 0x40) s_mask |= 0x20;
                break;
            case 6: case 7: // COM4/8: A, F
                if (enc[2] & 0x01) s_mask |= 0x01; if (enc[2] & 0x20) s_mask |= 0x02;
                if (enc[1] & 0x01) s_mask |= 0x04; if (enc[1] & 0x20) s_mask |= 0x08;
                if (enc[0] & 0x01) s_mask |= 0x10; if (enc[0] & 0x20) s_mask |= 0x20;
                break;
        }
        lcd_steps[offset + step] = (step % 2 == 0) ? (uint8_t)(~s_mask) : s_mask;
    }
}

void setDualDisplay(char l1, char l2, char l3, uint8_t dot_l,
                    char r1, char r2, char r3, uint8_t dot_r) {
    BuildDisplaySteps(0, l1, l2, l3, dot_l); // Лівий дисплей (NPN445 #1)
    BuildDisplaySteps(8, r1, r2, r3, dot_r); // Правий дисплей (NPN445 #2)
}

/* 16-крокове оновлення обох дисплеїв у перериванні TIM2 */
void LCD_Refresh(void) {
    /* 1. Переводимо всі 8 ліній COM у High-Z (VCC/2) */
    GPIOC->DDR &= (uint8_t)0x87; GPIOC->ODR &= (uint8_t)0x87; // PC3..PC6 = High-Z
    GPIOB->DDR &= (uint8_t)0xCF; GPIOB->ODR &= (uint8_t)0xCF; // PB4..PB5 = High-Z
    GPIOA->DDR &= (uint8_t)0xF9; GPIOA->ODR &= (uint8_t)0xF9; // PA1..PA2 = High-Z

    /* 2. Виставляємо маску сегментів для поточного кроку */
    WriteRawSegments(lcd_steps[current_step]);

    /* 3. Активуємо потрібний COM (парний крок = HIGH, непарний = LOW) */
    if (current_step < 8) {
        /* Дисплей 1: PC6 (COM1), PC5 (COM2), PC4 (COM3), PC3 (COM4) */
        if      (current_step < 2) { GPIOC->DDR |= 0x40; if (current_step == 0) GPIOC->ODR |= 0x40; }
        else if (current_step < 4) { GPIOC->DDR |= 0x20; if (current_step == 2) GPIOC->ODR |= 0x20; }
        else if (current_step < 6) { GPIOC->DDR |= 0x10; if (current_step == 4) GPIOC->ODR |= 0x10; }
        else                       { GPIOC->DDR |= 0x08; if (current_step == 6) GPIOC->ODR |= 0x08; }
    } else {
        /* Дисплей 2: PB5 (COM5), PB4 (COM6), PA2 (COM7), PA1 (COM8) */
        uint8_t s2 = current_step - 8;
        if      (s2 < 2) { GPIOB->DDR |= 0x20; if (s2 == 0) GPIOB->ODR |= 0x20; }
        else if (s2 < 4) { GPIOB->DDR |= 0x10; if (s2 == 2) GPIOB->ODR |= 0x10; }
        else if (s2 < 6) { GPIOA->DDR |= 0x04; if (s2 == 4) GPIOA->ODR |= 0x04; }
        else             { GPIOA->DDR |= 0x02; if (s2 == 6) GPIOA->ODR |= 0x02; }
    }

    if (++current_step > 15) current_step = 0;
}

void Timer_Config(void) {
    /* Піднімаємо частоту переривань у 2 рази (ARR = 15), щоб 16 кроків давали ті самі ~62 Гц на кадр */
    TIM2_TimeBaseInit(TIM2_PRESCALER_128, 15);
    TIM2_ITConfig(TIM2_IT_UPDATE, ENABLE);
    TIM2_Cmd(ENABLE);
}

void ADC_Config(void) {
    ADC1_DeInit();
    ADC1_Init(ADC1_CONVERSIONMODE_CONTINUOUS, ADC1_CHANNEL_5, ADC1_PRESSEL_FCPU_D8,
              ADC1_EXTTRIG_GPIO, DISABLE, ADC1_ALIGN_RIGHT, ADC1_SCHMITTTRIG_CHANNEL5, DISABLE);
    ADC1_StartConversion();
}

void main(void) {
    CLK_HSIPrescalerConfig(CLK_PRESCALER_HSIDIV1);
    GPIO_Config();
    Timer_Config();
    ADC_Config();
    enableInterrupts();

    /* Заставка на 6 цифр: "LES" + "HA " -> "202" + "6  " */
    setDualDisplay('S', 'E', 'L', 0, ' ', 'A', 'H', 0);
    for (delay_timer = 0; delay_timer < 300000; delay_timer++) nop();

    setDualDisplay('2', '0', '2', 0, ' ', ' ', '6', 0);
    for (delay_timer = 0; delay_timer < 300000; delay_timer++) nop();

    while (1) {
        uint32_t adc_sum = 0;
        uint8_t count;

        for (count = 0; count < 4; count++) {
            ADC1_StartConversion();
            while (ADC1_GetFlagStatus(ADC1_FLAG_EOC) == RESET);
            adc_sum += ADC1_GetConversionValue();
            for (delay_timer = 0; delay_timer < 1000; delay_timer++) nop();
        }

        adc_value = (uint16_t)(adc_sum / 4);
        voltage   = (uint16_t)(((uint32_t)adc_value * 340) / 1023); // 0.00 - 3.40 В
        percent   = (uint16_t)(((uint32_t)adc_value * 100) / 1023); // 000 - 100 %
        if (percent > 999) percent = 999;

        /* Лівий дисплей: Напруга (X.XX В), Правий дисплей: Відсоток шкали (000..100%) */
        setDualDisplay((voltage / 100) + '0', ((voltage % 100) / 10) + '0', (voltage % 10) + '0', 2,
                       (percent % 10) + '0',  ((percent % 100) / 10) + '0', (percent / 100) + '0', 0);

        for (delay_timer = 0; delay_timer < 200000; delay_timer++) nop();
    }
}
