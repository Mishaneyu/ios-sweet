#pragma once
/*
 * OnePlus 7T Pro ("hotdog", HD1913, Qualcomm SM8150-AC). Same SoC as the
 * LG G8S (shim-betalm): every address below is SoC-level and was checked
 * against the SM8150P v2 DTB in the stock OOS 11 boot.img and the
 * LineageOS android_kernel_oneplus_sm8150 tree (arch/arm64/boot/dts/19801).
 * Only the panel differs: 1440x3120 DSC command mode, fetched by two pipes.
 */

#define BOARD_NAME		"hotdog (OnePlus 7T Pro, SM8150)"

#define IMEM_RESTART_REASON	0x146bf65cUL	/* qcom,msm-imem@146bf000 restart_reason@65c */
#define RESTART_BOOTLOADER	0x77665500U
#define PSHOLD			0x0c264000UL	/* restart@c264000 */

#define GICD_BASE		0x17a00000UL
#define GICR_BASE		0x17a60000UL	/* 8 x 0x20000 */

#define UFS_BASE		0x01d84000UL	/* ufshc@1d84000 "ufs_mem" */

/*
 * APSS watchdog (qcom,wdt@17c10000, bark 11 s, pet 9.36 s; registers from
 * drivers/soc/qcom/watchdog_v2.c). ABL leaves it running for Linux to pet;
 * nothing pets it here, so the first XNU test reset after ~10 s. The shim
 * disables it the way Linux's msm_watchdog_disable does: WDT0_EN = 0.
 */
#define APSS_WDT_BASE		0x17c10000UL
#define WDT0_RST		0x04
#define WDT0_EN			0x08
#define WDT0_STS		0x0c
#define WDT0_BARK_TIME		0x10
#define WDT0_BITE_TIME		0x14

/* Splash: cont_splash_region 0x9c000000 + 0x2400000 (stock DTB). sde.c finds
 * the buffer ABL's pipes fetch from; the panel is 1440x3120 (lm-split
 * 720/720, so two pipes share one 5760-byte-row buffer). Not yet seen on a
 * phone: FB_FALLBACK is the start of the region. */
#define SPLASH_BASE		0x9c000000UL
#define SPLASH_SIZE		0x02400000UL
#define FB_FALLBACK		0x9c000000UL
#define PANEL_W			1440
#define PANEL_H			3120

/* MDSS / SDE (DPU 5.0) on SM8150, offsets relative to MDSS_BASE. */
#define MDSS_BASE		0x0ae00000UL
#define SDE_NUM_CTL		6
#define SDE_CTL_OFF(i)		(0x2000UL + 0x200UL * (i))
#define SDE_NUM_PP		6
#define SDE_PP_OFF(i)		(0x71000UL + 0x800UL * (i))	/* 0x71000..0x73800 */
#define SDE_NUM_SSPP		8
/* VIG0-3 at 0x5000 + 0x2000*i, DMA0-3 at 0x25000 + 0x2000*i */
#define SDE_SSPP_OFF(i)		((i) < 4 ? 0x5000UL + 0x2000UL * (i) : 0x25000UL + 0x2000UL * ((i) - 4))

/* DDR: low bank 0x80000000, high bank from 0x1_00000000 (8 GB phone). */
#define HIGH_BANK_BASE		0x100000000UL
