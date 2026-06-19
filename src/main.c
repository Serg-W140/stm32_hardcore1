#include "stm32f4xx.h"

// Глобальная переменная для режима (volatile обязателен, так как меняется в прерывании!)
volatile int mode = 0;
volatile int led_state = 0;
volatile uint32_t blink_counter = 0;

// 1. САМАЯ ГЛАВНАЯ МАГИЯ: Функция-обработчик прерывания (ISR)
// Её имя строго зафиксировано в таблице векторов STM32. 
// Процессор сам прыгнет сюда, как только нажмется кнопка PC13.
void EXTI15_10_IRQHandler(void) {

     // Проверяем: прерывание пришло именно от 13-й линии? (Регистр PR - Pending Register)
    if(EXTI->PR & EXTI_PR_PR13) {

      // Очищаем флаг прерывания, записав туда 1 (хардкорное правило STM32: флаги сбрасываются записью единицы)  
      EXTI->PR = EXTI_PR_PR13;

      // Микро-пауза против дребезга контактов прямо внутри прерывания
      for(volatile int i = 0; i < 40000; i++);

      // Проверяем, что кнопка все еще нажата (пин PC13 прижат к нулю)
      if((GPIOC->IDR & (1 << 13)) == 0) {
        mode = !mode;// Переключаем режим мигания!

        // Если режим выключили — сразу гасим светодиод
        if (mode == 0) {
            GPIOA->ODR &= ~(1 << 5);
            led_state = 0;
        }
      }
    }
}

int main(void) {
      // 2. Включаем тактирование GPIOA, GPIOC и системного конфигуратора SYSCFG
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN; // Пульс для рубильника прерываний

     // 3. Настраиваем пины PA5 (выход) и PC13 (вход)
    GPIOA->MODER |= (1 << GPIO_MODER_MODER5_Pos);
    GPIOC->MODER &= ~(3 << (13 * 2));

    // 4. Настройка железа прерываний
    // Рубильник SYSCFG: подключаем 13-ю линию EXTI к порту С (пишем 0х02 в нужные биты)
    SYSCFG->EXTICR[3] &= ~(0xF << 4); // Очищаем 4 бита для EXTI13
    SYSCFG->EXTICR[3] |= (0x2 << 4); // Записывае 0b0010 (код потра GPIOC)

    // Настраиваем линию EXTI13 на прерывание по падающему фронту (нажатие кнопки к земле)
    EXTI->FTSR |= EXTI_FTSR_TR13; // Falling Trigger (падающий фронт)
    EXTI->IMR |= EXTI_IMR_MR13; // Снимаем маску (разрешаем работу линии EXTI13)

    // Включаем прерывание EXTI15_10 в главном контроллере ядра AMR (NVIC)
    NVIC_EnableIRQ(EXTI15_10_IRQn);
    // Задаем ему высокий приоритет
    NVIC_SetPriority(EXTI15_10_IRQn, 1);

    while(1) {
        // 5. В главном цикле нет никакого опроса кнопки!
        // Процессор занимается только миганием, елси режим включен.
        if(mode == 1) {
            blink_counter++;
            if(blink_counter > 120000) {
                blink_counter = 0;
                led_state = !led_state;

                if(led_state) {
                    GPIOA->ODR |= (1 << 5);
                } else {
                    GPIOA->ODR &= ~(1 << 5);
                }
            }
        }
    }
}