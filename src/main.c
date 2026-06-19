#include "stm32f4xx.h"

volatile int mode = 0;
volatile uint32_t sys_ticks = 0; // Счетчик миллисекунд

// 1. Системный таймер (тикает каждые 1 мс)
void SysTick_Hanlder(void) {
    sys_ticks++;

    // Если режим "минания" включен, и прошло 500мс
    if (mode == 1 && (sys_ticks % 500 == 0)) {
        GPIOA->ODR ^= GPIO_ODR_ODR_5; // Инвентируем состояние светодиода PA5
    }
}

// 2. Обработчик кнопки (EXTI13)
void EXTI15_10_IRQHandler(void) {
    if(EXTI->PR & EXTI_PR_PR13) {
        EXTI->PR = EXTI_PR_PR13;
        EXTI->IMR &= ~EXTI_IMR_MR13; // Маскируем кнопку на время антидребезга

        TIM6->CNT = 0;
        TIM6->CR1 |= TIM_CR1_CEN; // Запуск TIM6 на 40 мс
    }
}

// 3. Обработчик антидребезга (TIM6)
void TIM6_DAC_IRQHandler(void) {
    if (TIM6->SR & TIM_SR_UIF) {
        TIM6->SR = ~TIM_SR_UIF;
        TIM6->CR1 &= ~TIM_CR1_CEN; // Останавливаем таймер

        // Если кнопка все еще нажата (ноль на PC13)
        if ((GPIOC->IDR & (1 << 13)) == 0) {
            mode = !mode; // Переключаем режим

            if (mode == 0) {
                GPIOA->BSRR = GPIO_BSRR_BR5; // Гасим светодиод атомарно
            }
        }
        EXTI->IMR |= EXTI_IMR_MR13; // Возвращаем прерывание кнопки
    }
}

int main(void) {
    // Включаем тактирование
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;

    // Конфигурация GPIO
    GPIOA->MODER |= (1 << GPIO_MODER_MODE5_Pos); // PA5 - выход (LED)
    GPIOC->MODER &= ~(3 << (13 * 2));            // PC13 - вход  (Button)

    // Настройка EXTI13 для кнопки PC13
    SYSCFG->EXTICR[3] &= ~(0xF << 4);
    SYSCFG->EXTICR[3] |= (0x2 << 4);
    EXTI->FTSR |= EXTI_FTSR_TR13;
    EXTI->IMR |= EXTI_IMR_MR13;

    // Настройка TIM6 (антидребезг 40мс при частоте HSI 16 МГц)
    TIM6->PSC = 16000 - 1;
    TIM6->ARR = 40;
    TIM6->DIER |= TIM_DIER_UIE;

    // --- Настройка SYSTICK (1 mc) ---
    // Частота процессора по умолчанию 16 000 000 Гц.
    // Чтобы получить прерывания раз в 1 мс, делим частоту на 1000.
    SysTick_Config(16000000/1000);

    // Разрешаем прерывание в NVIC
    NVIC_EnableIRQ(EXTI15_10_IRQn);
    NVIC_SetPriority(EXTI15_10_IRQn, 1);
    NVIC_EnableIRQ(TIM6_DAC_IRQn);
    NVIC_SetPriority(TIM6_DAC_IRQn, 2);

    // Главный цикл абсолютно пуст и зацищен от выеданяи ресурсов
    while(1) {
        __WFI(); // Процессор спит. Просыпается только по SysTick (раз в 1мс), кнопке или TIM6.
    }
}