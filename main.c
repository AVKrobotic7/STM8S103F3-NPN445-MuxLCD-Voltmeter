#include "stm8s.h"
#include "stm8s_delay.h"


/* ГЛОБАЛЬНІ ЗМІННІ */
uint8_t lcd_steps[8]; 
uint8_t current_step = 0;
uint32_t delay_timer;
uint16_t adc_value = 0;
uint16_t voltage = 0; // Напруга помножена на 100 (напр. 340 = 3.40В)
//uint16_t s = 0;

void GPIO_Config(void) {
    // GPIO & Timer config (як раніше)
    GPIOD->DDR |= 0x5C; GPIOD->CR1 |= 0x5C;
    GPIOA->DDR |= 0x08; GPIOA->CR1 |= 0x08;
    GPIOC->DDR |= 0x80; GPIOC->CR1 |= 0x80; 
    GPIOC->DDR &= (uint8_t)(~0x78);
	}

/* Таблиця кодування символів */
uint8_t get_encoding(char c) {
    switch (c) {
        case 'L': return 0x38; case 'E': return 0x79; case 'S': return 0x6D;
        case 'H': return 0x76; case 'A': return 0x77; case '2': return 0x5B;
        case '0': return 0x3F; case '6': return 0x7D; case '.': return 0x80;
        case ' ': return 0x00;
        default: if(c >= '0' && c <= '9') {
            const uint8_t nums[] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
            return nums[c-'0'];
        } return 0x00;
    }
}

/* Вивід на сегменти (S1:PD3, S2:PA3, S3:PD2, S4:PD4, S5:PD6, S6:PC7) */
void WriteRawSegments(uint8_t mask) {
    if (mask & 0x01) GPIOD->ODR |= 0x08; else GPIOD->ODR &= (uint8_t)(~0x08);
    if (mask & 0x02) GPIOA->ODR |= 0x08; else GPIOA->ODR &= (uint8_t)(~0x08);
    if (mask & 0x04) GPIOD->ODR |= 0x04; else GPIOD->ODR &= (uint8_t)(~0x04);
    if (mask & 0x08) GPIOD->ODR |= 0x10; else GPIOD->ODR &= (uint8_t)(~0x10);
    if (mask & 0x10) GPIOD->ODR |= 0x40; else GPIOD->ODR &= (uint8_t)(~0x40);
    if (mask & 0x20) GPIOC->ODR |= 0x80; else GPIOC->ODR &= (uint8_t)(~0x80);
}

/* Формування матриці SEG/COM для 3-х символів */
void setDisplay(char c1, char c2, char c3, uint8_t dot_pos) {
    uint8_t enc[3], step, s_mask, k;
    enc[2] = get_encoding(c1); enc[1] = get_encoding(c2); enc[0] = get_encoding(c3);
    if (dot_pos == 2) enc[2] |= 0x80; // Крапка після 1-ї цифри
    
    for (step = 0; step < 8; step++) {
        s_mask = 0;
        switch(step) {
            case 0: case 1: // COM1: D
                if(enc[2] & 0x08) s_mask |= 0x02; if(enc[1] & 0x08) s_mask |= 0x08; if(enc[0] & 0x08) s_mask |= 0x20; break;
            case 2: case 3: // COM2: C, E
                if(enc[2] & 0x04) s_mask |= 0x01; if(enc[2] & 0x10) s_mask |= 0x02;
                if(enc[1] & 0x04) s_mask |= 0x04; if(enc[1] & 0x10) s_mask |= 0x08;
                if(enc[0] & 0x04) s_mask |= 0x10; if(enc[0] & 0x10) s_mask |= 0x20; break;
            case 4: case 5: // COM3: B, G
                if(enc[2] & 0x02) s_mask |= 0x01; if(enc[2] & 0x40) s_mask |= 0x02;
                if(enc[1] & 0x02) s_mask |= 0x04; if(enc[1] & 0x40) s_mask |= 0x08;
                if(enc[0] & 0x02) s_mask |= 0x10; if(enc[0] & 0x40) s_mask |= 0x20; break;
            case 6: case 7: // COM4: A, F
                if(enc[2] & 0x01) s_mask |= 0x01; if(enc[2] & 0x20) s_mask |= 0x02;
                if(enc[1] & 0x01) s_mask |= 0x04; if(enc[1] & 0x20) s_mask |= 0x08;
                if(enc[0] & 0x01) s_mask |= 0x10; if(enc[0] & 0x20) s_mask |= 0x20; break;
        }
        lcd_steps[step] = (step % 2 == 0) ? (uint8_t)(~s_mask) : s_mask;
    }
}

/* Приберіть слово static, якщо воно є */
void LCD_Refresh(void) {
    GPIOC->DDR &= (uint8_t)0x87; GPIOC->ODR &= (uint8_t)0x87;
    WriteRawSegments(lcd_steps[current_step]);
    if (current_step < 2) { GPIOC->DDR |= 0x40; if (current_step == 0) GPIOC->ODR |= 0x40; }
    else if (current_step < 4) { GPIOC->DDR |= 0x20; if (current_step == 2) GPIOC->ODR |= 0x20; }
    else if (current_step < 6) { GPIOC->DDR |= 0x10; if (current_step == 4) GPIOC->ODR |= 0x10; }
    else { GPIOC->DDR |= 0x08; if (current_step == 6) GPIOC->ODR |= 0x08; }
    if (++current_step > 7) current_step = 0;
}

void Timer_Config(void) {
		TIM2_TimeBaseInit(TIM2_PRESCALER_128, 30);
    TIM2_ITConfig(TIM2_IT_UPDATE, ENABLE);
    TIM2_Cmd(ENABLE);
	}

/* Ініціалізація АЦП (PD5) */
void ADC_Config(void) {
    ADC1_DeInit();
    ADC1_Init(ADC1_CONVERSIONMODE_CONTINUOUS, ADC1_CHANNEL_5, ADC1_PRESSEL_FCPU_D8, 
              ADC1_EXTTRIG_GPIO, DISABLE, ADC1_ALIGN_RIGHT, ADC1_SCHMITTTRIG_CHANNEL5, DISABLE);
    ADC1_StartConversion();
}

void main(void) {
    // Масив символів для послідовного виводу
    // Додаємо пробіли на початку і в кінці для плавного входу/виходу
    char intro[] = "   LESHA2026   ";
		//char intro[] = "   6202AHSEL   ";
    uint8_t p;
		uint8_t display_idx;
    
    CLK_HSIPrescalerConfig(CLK_PRESCALER_HSIDIV1);
    GPIO_Config();
		Timer_Config();    
    ADC_Config();
    enableInterrupts();

    /* ЗАСТАВКА: Рух LES -> ESH -> SHA ... */
    /* ЗАСТАВКА: Послідовний вивід фраз */
    
    // LES
    setDisplay('S', 'E', 'L', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    // ESH
    setDisplay('H', 'S', 'E', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    // SHA
    setDisplay('A', 'H', 'S', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    // HA2
    setDisplay('2', 'A', 'H', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    // A20
    setDisplay('0', '2', 'A', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    // 202
    setDisplay('2', '0', '2', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    // 026
    setDisplay('6', '2', '0', 0);
    for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();

    /* БЕЗКІНЕЧНИЙ ЦИКЛ: Вольтметр (3.4В макс) */
        while (1) {
        uint32_t adc_sum = 0; // Глобальна або локальна змінна для суми
        uint8_t count;

        // 1. Накопичуємо 4 значення
        for(count = 0; count < 4; count++) {
            ADC1_StartConversion(); // Запуск кожного вимірювання
            while(ADC1_GetFlagStatus(ADC1_FLAG_EOC) == RESET); // Чекаємо завершення
            adc_sum += ADC1_GetConversionValue();
            
            // Невелика пауза між замірами для стабільності
            for(delay_timer = 0; delay_timer < 1000; delay_timer++) nop();
        }

        // 2. Обчислюємо середнє (ділимо суму на 4)
        adc_value = (uint16_t)(adc_sum / 4);

        // 3. Перераховуємо в напругу (макс 3.4В)
        // (adc * 340) / 1023
        voltage = (uint16_t)(((uint32_t)adc_value * 340) / 1023);
        
        // 4. Виводимо на екран з крапкою
        setDisplay((voltage/100)+'0', ((voltage%100)/10)+'0', (voltage%10)+'0', 2);

        // Пауза перед наступним оновленням екрана (~0.2 сек)
        for(delay_timer = 0; delay_timer < 200000; delay_timer++) nop();
    }

}
