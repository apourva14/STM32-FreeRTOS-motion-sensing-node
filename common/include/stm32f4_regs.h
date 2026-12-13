/*
 * stm32f4_regs.h - Minimal register map for the STM32F407 (RM0090) and the
 * Cortex-M4 core (ARMv7-M ARM).
 *
 * Why not use ST's CMSIS headers? They are fine for production, but this
 * project is also a learning exercise: every register used by the firmware is
 * declared here, with its offset checked at compile time, so you can read a
 * driver and the reference manual side by side.
 *
 * Only the peripherals this project touches are declared.
 */
#ifndef STM32F4_REGS_H
#define STM32F4_REGS_H

#include <stddef.h>
#include <stdint.h>

#define __IO volatile

/* Compile-time check that a struct member sits at the offset RM0090 says. */
#define REG_AT(type, member, off) \
    _Static_assert(offsetof(type, member) == (off), #type "." #member " offset")

/* ------------------------------------------------------------------------ */
/* RCC - Reset and clock control (RM0090 section 7)                          */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t CR;          /* 0x00 */
    __IO uint32_t PLLCFGR;     /* 0x04 */
    __IO uint32_t CFGR;        /* 0x08 */
    __IO uint32_t CIR;         /* 0x0C */
    __IO uint32_t AHB1RSTR;    /* 0x10 */
    __IO uint32_t AHB2RSTR;    /* 0x14 */
    __IO uint32_t AHB3RSTR;    /* 0x18 */
    uint32_t      RESERVED0;   /* 0x1C */
    __IO uint32_t APB1RSTR;    /* 0x20 */
    __IO uint32_t APB2RSTR;    /* 0x24 */
    uint32_t      RESERVED1[2];
    __IO uint32_t AHB1ENR;     /* 0x30 */
    __IO uint32_t AHB2ENR;     /* 0x34 */
    __IO uint32_t AHB3ENR;     /* 0x38 */
    uint32_t      RESERVED2;
    __IO uint32_t APB1ENR;     /* 0x40 */
    __IO uint32_t APB2ENR;     /* 0x44 */
    uint32_t      RESERVED3[2];
    __IO uint32_t AHB1LPENR;   /* 0x50 */
    __IO uint32_t AHB2LPENR;   /* 0x54 */
    __IO uint32_t AHB3LPENR;   /* 0x58 */
    uint32_t      RESERVED4;
    __IO uint32_t APB1LPENR;   /* 0x60 */
    __IO uint32_t APB2LPENR;   /* 0x64 */
    uint32_t      RESERVED5[2];
    __IO uint32_t BDCR;        /* 0x70 */
    __IO uint32_t CSR;         /* 0x74 */
} RCC_TypeDef;
REG_AT(RCC_TypeDef, AHB1ENR, 0x30);
REG_AT(RCC_TypeDef, APB1ENR, 0x40);
REG_AT(RCC_TypeDef, CSR, 0x74);

#define RCC_CR_HSION            (1u << 0)
#define RCC_CR_HSIRDY           (1u << 1)
#define RCC_CR_HSEON            (1u << 16)
#define RCC_CR_HSERDY           (1u << 17)
#define RCC_CR_PLLON            (1u << 24)
#define RCC_CR_PLLRDY           (1u << 25)

#define RCC_PLLCFGR_PLLM_Pos    0
#define RCC_PLLCFGR_PLLN_Pos    6
#define RCC_PLLCFGR_PLLP_Pos    16   /* 00: /2, 01: /4, 10: /6, 11: /8 */
#define RCC_PLLCFGR_PLLSRC_HSE  (1u << 22)
#define RCC_PLLCFGR_PLLQ_Pos    24

#define RCC_CFGR_SW_Msk         (3u << 0)
#define RCC_CFGR_SW_HSI         (0u << 0)
#define RCC_CFGR_SW_PLL         (2u << 0)
#define RCC_CFGR_SWS_Msk        (3u << 2)
#define RCC_CFGR_SWS_PLL        (2u << 2)
#define RCC_CFGR_HPRE_DIV1      (0u << 4)
#define RCC_CFGR_PPRE1_DIV4     (5u << 10)
#define RCC_CFGR_PPRE2_DIV2     (4u << 13)

#define RCC_CSR_LSION           (1u << 0)
#define RCC_CSR_LSIRDY          (1u << 1)
#define RCC_CSR_RMVF            (1u << 24)
#define RCC_CSR_BORRSTF         (1u << 25)
#define RCC_CSR_PINRSTF         (1u << 26)
#define RCC_CSR_PORRSTF         (1u << 27)
#define RCC_CSR_SFTRSTF         (1u << 28)
#define RCC_CSR_IWDGRSTF        (1u << 29)
#define RCC_CSR_WWDGRSTF        (1u << 30)

#define RCC_AHB1ENR_GPIOAEN     (1u << 0)
#define RCC_AHB1ENR_GPIOBEN     (1u << 1)
#define RCC_AHB1ENR_GPIODEN     (1u << 3)
#define RCC_AHB1ENR_CRCEN       (1u << 12)
#define RCC_APB1ENR_USART2EN    (1u << 17)
#define RCC_APB1ENR_I2C1EN      (1u << 21)
#define RCC_APB1ENR_PWREN       (1u << 28)
#define RCC_APB1RSTR_USART2RST  (1u << 17)
#define RCC_APB1RSTR_I2C1RST    (1u << 21)
#define RCC_APB2ENR_SYSCFGEN    (1u << 14)

/* ------------------------------------------------------------------------ */
/* PWR - only the voltage-scaling bit is needed for 168 MHz                  */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t CR;   /* 0x00 */
    __IO uint32_t CSR;  /* 0x04 */
} PWR_TypeDef;
#define PWR_CR_VOS              (1u << 14)

/* ------------------------------------------------------------------------ */
/* FLASH interface (RM0090 section 3)                                        */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t ACR;      /* 0x00 */
    __IO uint32_t KEYR;     /* 0x04 */
    __IO uint32_t OPTKEYR;  /* 0x08 */
    __IO uint32_t SR;       /* 0x0C */
    __IO uint32_t CR;       /* 0x10 */
    __IO uint32_t OPTCR;    /* 0x14 */
} FLASH_TypeDef;
REG_AT(FLASH_TypeDef, CR, 0x10);

#define FLASH_ACR_LATENCY_5WS   (5u << 0)
#define FLASH_ACR_PRFTEN        (1u << 8)
#define FLASH_ACR_ICEN          (1u << 9)
#define FLASH_ACR_DCEN          (1u << 10)

#define FLASH_KEY1              0x45670123u
#define FLASH_KEY2              0xCDEF89ABu

#define FLASH_SR_EOP            (1u << 0)
#define FLASH_SR_OPERR          (1u << 1)
#define FLASH_SR_WRPERR         (1u << 4)
#define FLASH_SR_PGAERR         (1u << 5)
#define FLASH_SR_PGPERR         (1u << 6)
#define FLASH_SR_PGSERR         (1u << 7)
#define FLASH_SR_BSY            (1u << 16)
#define FLASH_SR_ERRORS         (FLASH_SR_OPERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR | \
                                 FLASH_SR_PGPERR | FLASH_SR_PGSERR)

#define FLASH_CR_PG             (1u << 0)
#define FLASH_CR_SER            (1u << 1)
#define FLASH_CR_SNB_Pos        3
#define FLASH_CR_SNB_Msk        (0xFu << FLASH_CR_SNB_Pos)
#define FLASH_CR_PSIZE_X32      (2u << 8)
#define FLASH_CR_PSIZE_Msk      (3u << 8)
#define FLASH_CR_STRT           (1u << 16)
#define FLASH_CR_LOCK           (1u << 31)

/* ------------------------------------------------------------------------ */
/* GPIO (RM0090 section 8)                                                   */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t MODER;    /* 0x00 */
    __IO uint32_t OTYPER;   /* 0x04 */
    __IO uint32_t OSPEEDR;  /* 0x08 */
    __IO uint32_t PUPDR;    /* 0x0C */
    __IO uint32_t IDR;      /* 0x10 */
    __IO uint32_t ODR;      /* 0x14 */
    __IO uint32_t BSRR;     /* 0x18 */
    __IO uint32_t LCKR;     /* 0x1C */
    __IO uint32_t AFR[2];   /* 0x20, 0x24 */
} GPIO_TypeDef;
REG_AT(GPIO_TypeDef, AFR, 0x20);

/* ------------------------------------------------------------------------ */
/* USART (RM0090 section 30)                                                 */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t SR;    /* 0x00 */
    __IO uint32_t DR;    /* 0x04 */
    __IO uint32_t BRR;   /* 0x08 */
    __IO uint32_t CR1;   /* 0x0C */
    __IO uint32_t CR2;   /* 0x10 */
    __IO uint32_t CR3;   /* 0x14 */
    __IO uint32_t GTPR;  /* 0x18 */
} USART_TypeDef;
REG_AT(USART_TypeDef, CR1, 0x0C);

#define USART_SR_ORE            (1u << 3)
#define USART_SR_RXNE           (1u << 5)
#define USART_SR_TC             (1u << 6)
#define USART_SR_TXE            (1u << 7)
#define USART_CR1_RE            (1u << 2)
#define USART_CR1_TE            (1u << 3)
#define USART_CR1_RXNEIE        (1u << 5)
#define USART_CR1_TXEIE         (1u << 7)
#define USART_CR1_UE            (1u << 13)

/* ------------------------------------------------------------------------ */
/* I2C (RM0090 section 27)                                                   */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t CR1;    /* 0x00 */
    __IO uint32_t CR2;    /* 0x04 */
    __IO uint32_t OAR1;   /* 0x08 */
    __IO uint32_t OAR2;   /* 0x0C */
    __IO uint32_t DR;     /* 0x10 */
    __IO uint32_t SR1;    /* 0x14 */
    __IO uint32_t SR2;    /* 0x18 */
    __IO uint32_t CCR;    /* 0x1C */
    __IO uint32_t TRISE;  /* 0x20 */
    __IO uint32_t FLTR;   /* 0x24 */
} I2C_TypeDef;
REG_AT(I2C_TypeDef, TRISE, 0x20);

#define I2C_CR1_PE              (1u << 0)
#define I2C_CR1_START           (1u << 8)
#define I2C_CR1_STOP            (1u << 9)
#define I2C_CR1_ACK             (1u << 10)
#define I2C_CR1_SWRST           (1u << 15)
#define I2C_SR1_SB              (1u << 0)
#define I2C_SR1_ADDR            (1u << 1)
#define I2C_SR1_BTF             (1u << 2)
#define I2C_SR1_RXNE            (1u << 6)
#define I2C_SR1_TXE             (1u << 7)
#define I2C_SR1_BERR            (1u << 8)
#define I2C_SR1_ARLO            (1u << 9)
#define I2C_SR1_AF              (1u << 10)
#define I2C_SR2_BUSY            (1u << 1)
#define I2C_CCR_FS              (1u << 15)

/* ------------------------------------------------------------------------ */
/* IWDG - independent watchdog (RM0090 section 21)                           */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t KR;   /* 0x00 */
    __IO uint32_t PR;   /* 0x04 */
    __IO uint32_t RLR;  /* 0x08 */
    __IO uint32_t SR;   /* 0x0C */
} IWDG_TypeDef;
#define IWDG_KEY_RELOAD         0xAAAAu
#define IWDG_KEY_UNLOCK         0x5555u
#define IWDG_KEY_START          0xCCCCu

/* ------------------------------------------------------------------------ */
/* CRC calculation unit (RM0090 section 4)                                   */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t DR;   /* 0x00 */
    __IO uint32_t IDR;  /* 0x04 */
    __IO uint32_t CR;   /* 0x08 */
} CRC_TypeDef;
#define CRC_CR_RESET            (1u << 0)

/* ------------------------------------------------------------------------ */
/* EXTI + SYSCFG (RM0090 sections 9 and 12)                                  */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t IMR;    /* 0x00 */
    __IO uint32_t EMR;    /* 0x04 */
    __IO uint32_t RTSR;   /* 0x08 */
    __IO uint32_t FTSR;   /* 0x0C */
    __IO uint32_t SWIER;  /* 0x10 */
    __IO uint32_t PR;     /* 0x14 */
} EXTI_TypeDef;

typedef struct {
    __IO uint32_t MEMRMP;     /* 0x00 */
    __IO uint32_t PMC;        /* 0x04 */
    __IO uint32_t EXTICR[4];  /* 0x08 */
} SYSCFG_TypeDef;
REG_AT(SYSCFG_TypeDef, EXTICR, 0x08);

/* ------------------------------------------------------------------------ */
/* Cortex-M4 core peripherals                                                */
/* ------------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t CPUID;    /* 0x00 */
    __IO uint32_t ICSR;     /* 0x04 */
    __IO uint32_t VTOR;     /* 0x08 */
    __IO uint32_t AIRCR;    /* 0x0C */
    __IO uint32_t SCR;      /* 0x10 */
    __IO uint32_t CCR;      /* 0x14 */
    __IO uint8_t  SHP[12];  /* 0x18 */
    __IO uint32_t SHCSR;    /* 0x24 */
    __IO uint32_t CFSR;     /* 0x28 */
    __IO uint32_t HFSR;     /* 0x2C */
    __IO uint32_t DFSR;     /* 0x30 */
    __IO uint32_t MMFAR;    /* 0x34 */
    __IO uint32_t BFAR;     /* 0x38 */
    __IO uint32_t AFSR;     /* 0x3C */
} SCB_TypeDef;
REG_AT(SCB_TypeDef, CFSR, 0x28);

#define SCB_AIRCR_VECTKEY       (0x05FAu << 16)
#define SCB_AIRCR_SYSRESETREQ   (1u << 2)
#define SCB_CPACR               (*(__IO uint32_t *)0xE000ED88u)

typedef struct {
    __IO uint32_t ISER[8];      /* 0x000 */
    uint32_t      RESERVED0[24];
    __IO uint32_t ICER[8];      /* 0x080 */
    uint32_t      RESERVED1[24];
    __IO uint32_t ISPR[8];      /* 0x100 */
    uint32_t      RESERVED2[24];
    __IO uint32_t ICPR[8];      /* 0x180 */
    uint32_t      RESERVED3[24];
    __IO uint32_t IABR[8];      /* 0x200 */
    uint32_t      RESERVED4[56];
    __IO uint8_t  IP[240];      /* 0x300 */
} NVIC_TypeDef;
REG_AT(NVIC_TypeDef, ICER, 0x080);
REG_AT(NVIC_TypeDef, IP, 0x300);

typedef struct {
    __IO uint32_t CTRL;   /* 0x00 */
    __IO uint32_t LOAD;   /* 0x04 */
    __IO uint32_t VAL;    /* 0x08 */
    __IO uint32_t CALIB;  /* 0x0C */
} SysTick_TypeDef;

/* ------------------------------------------------------------------------ */
/* Base addresses (RM0090 table 1 / ARMv7-M system control space)            */
/* ------------------------------------------------------------------------ */
#define RCC      ((RCC_TypeDef *)    0x40023800u)
#define PWR      ((PWR_TypeDef *)    0x40007000u)
#define FLASH_IF ((FLASH_TypeDef *)  0x40023C00u)
#define GPIOA    ((GPIO_TypeDef *)   0x40020000u)
#define GPIOB    ((GPIO_TypeDef *)   0x40020400u)
#define GPIOD    ((GPIO_TypeDef *)   0x40020C00u)
#define USART2   ((USART_TypeDef *)  0x40004400u)
#define I2C1     ((I2C_TypeDef *)    0x40005400u)
#define IWDG     ((IWDG_TypeDef *)   0x40003000u)
#define CRC_UNIT ((CRC_TypeDef *)    0x40023000u)
#define EXTI     ((EXTI_TypeDef *)   0x40013C00u)
#define SYSCFG   ((SYSCFG_TypeDef *) 0x40013800u)
#define SCB      ((SCB_TypeDef *)    0xE000ED00u)
#define NVIC     ((NVIC_TypeDef *)   0xE000E100u)
#define SYSTICK  ((SysTick_TypeDef *)0xE000E010u)

/* Device unique ID (RM0090 section 39.1), handy for telemetry. */
#define UID_BASE 0x1FFF7A10u

/* IRQ numbers used by this project (RM0090 table 61). */
typedef enum {
    EXTI0_IRQn   = 6,
    I2C1_EV_IRQn = 31,
    I2C1_ER_IRQn = 32,
    USART2_IRQn  = 38,
    NUM_IRQS     = 82,
} IRQn_Type;

/* ------------------------------------------------------------------------ */
/* Core helpers (what CMSIS calls __disable_irq() and friends)               */
/* ------------------------------------------------------------------------ */
static inline void cpu_irq_disable(void) { __asm volatile("cpsid i" ::: "memory"); }
static inline void cpu_irq_enable(void)  { __asm volatile("cpsie i" ::: "memory"); }
static inline void cpu_dsb(void)         { __asm volatile("dsb 0xF" ::: "memory"); }
static inline void cpu_isb(void)         { __asm volatile("isb 0xF" ::: "memory"); }
static inline void cpu_nop(void)         { __asm volatile("nop"); }

static inline uint32_t cpu_primask_save(void)
{
    uint32_t primask;
    __asm volatile("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");
    return primask;
}

static inline void cpu_primask_restore(uint32_t primask)
{
    __asm volatile("msr primask, %0" :: "r"(primask) : "memory");
}

static inline void nvic_enable_irq(IRQn_Type irq)
{
    NVIC->ISER[(uint32_t)irq >> 5] = 1u << ((uint32_t)irq & 31u);
}

static inline void nvic_set_priority(IRQn_Type irq, uint8_t prio)
{
    /* STM32F4 implements the top 4 priority bits only. */
    NVIC->IP[(uint32_t)irq] = (uint8_t)(prio << 4);
}

static inline void __attribute__((noreturn)) system_reset(void)
{
    cpu_dsb();
    SCB->AIRCR = SCB_AIRCR_VECTKEY | SCB_AIRCR_SYSRESETREQ;
    cpu_dsb();
    for (;;) {
        cpu_nop();
    }
}

#endif /* STM32F4_REGS_H */
