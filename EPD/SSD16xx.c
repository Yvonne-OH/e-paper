#include "EPD_driver.h"
#include <string.h>

bool SSD16xx_ReadBusy(epd_model_t* epd) { return EPD_ReadBusy(); }

static void SSD16xx_WaitBusy(uint16_t timeout) { EPD_WaitBusy(true, timeout); }

static void SSD16xx_Update(uint8_t seq) {
    EPD_Write(SSD16xx_DISP_CTRL2, seq);
    EPD_WriteCmd(SSD16xx_MASTER_ACTIVATE);
}

int8_t SSD16xx_ReadTemp(epd_model_t* epd) {
    SSD16xx_Update(0xB1);
    SSD16xx_WaitBusy(500);
    EPD_WriteCmd(SSD16xx_TSENSOR_READ);
    return (int8_t)EPD_ReadByte();
}

static void SSD16xx_SetWindow(epd_model_t* epd, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    EPD_Write(SSD16xx_ENTRY_MODE, 0x03);  // set ram entry mode: x increase, y increase
    switch (epd->ic) {
        case DRV_IC_SSD1677:
            EPD_Write(SSD16xx_RAM_XPOS, x % 256, x / 256, (x + w - 1) % 256, (x + w - 1) / 256);
            EPD_Write(SSD16xx_RAM_XCOUNT, x % 256, x / 256);
            break;
        default:
            EPD_Write(SSD16xx_RAM_XPOS, x / 8, (x + w - 1) / 8);
            EPD_Write(SSD16xx_RAM_YPOS, y % 256, y / 256, (y + h - 1) % 256, (y + h - 1) / 256);
            EPD_Write(SSD16xx_RAM_XCOUNT, x / 8);
            break;
    }
    EPD_Write(SSD16xx_RAM_YPOS, y % 256, y / 256, (y + h - 1) % 256, (y + h - 1) / 256);
    EPD_Write(SSD16xx_RAM_YCOUNT, y % 256, y / 256);
}

#ifdef HINK_029_ONLY
// This panel reads back ten groups, not the seven-group SSD1619A format.
// Load temperature compensation first (read_temp), retain factory voltages,
// and replace only the volatile drive table. Do not touch waveform OTP.
static bool ink_load_clean_lut(void) {
    uint8_t check[107];
    EPD_WriteCmd(SSD16xx_READ_LUT);
    EPD_ReadData(check, sizeof check);
    // Identify the 10-group BWR mapping. Timings and voltages change across
    // temperature bins, even between 24.5 and 25.5 C on this same panel.
    const uint8_t bw[] = {0,0x22,0x66,0x84,0x51,0x10,4,4,0x10,0,
                          0,0x46,0x66,0x84,0xa8,8,0,0x20,8,0};
    if (memcmp(check, bw, sizeof bw) || memcmp(check+20, check+30, 10) ||
        check[22] != 0x66 || check[43] != 0x48 || check[44] != 0x60) return false;

    uint8_t lut[100];
    ink_clean_lut(lut);
    EPD_WriteCmd(SSD16xx_WRITE_LUT);
    EPD_WriteData(lut, sizeof lut);
    SSD16xx_WaitBusy(200);
    EPD_WriteCmd(SSD16xx_READ_LUT);
    EPD_ReadData(check, sizeof check);
    return !memcmp(lut, check, sizeof lut);
}

ink_result_t SSD16xx_ClockPartial(epd_model_t* epd, unsigned old_digit, unsigned digit, bool plain) {
    if (epd->id != HINK_029_BWR || !ink_load_clean_lut()) return INK_UNSUPPORTED;
    EPD_Write(SSD16xx_BORDER_CTRL, 0xC0);
    EPD_Write(SSD16xx_DISP_CTRL1, 0x00, 0x00);

    // Power is removed between updates. Restore the hold mask after every wake.
    // RAM1 is immaterial outside the cell as both hold rows have zero drive.
    SSD16xx_SetWindow(epd, 0, 0, epd->width, epd->height);
    EPD_FillRAM(SSD16xx_WRITE_RAM2, 0xff, epd->width / 8 * epd->height);
    // Keep white margins and inter-stroke spaces at rest.
    ink_cell_t old=InkClockCell(old_digit,plain);
    ink_cell_t cell=InkClockCell(digit,plain);
    unsigned bytes=cell.w*cell.h/8;
    const unsigned x = epd->width - cell.y - cell.h;
    SSD16xx_SetWindow(epd, x, cell.x, cell.h, cell.w);
    EPD_WriteCmd(SSD16xx_WRITE_RAM1);
    uint8_t block[60];
    for (unsigned i = 0; i < bytes; i += sizeof block) {
        unsigned n = bytes - i;
        if (n > sizeof block) n = sizeof block;
        memcpy(block, cell.bits + i, n);
        EPD_WriteData(block, n);
    }
    SSD16xx_SetWindow(epd, x, cell.x, cell.h, cell.w);
    EPD_WriteCmd(SSD16xx_WRITE_RAM2);
    for (unsigned i = 0; i < bytes; i += sizeof block) {
        unsigned n = bytes - i;
        if (n > sizeof block) n = sizeof block;
        for (unsigned k=0; k<n; ++k)
            block[k]=ink_hold_mask(old.bits[i+k],cell.bits[i+k]);
        EPD_WriteData(block,n);
    }
    SSD16xx_Update(0xC7); // Run RAM LUT, then disable analog and clock.
    delay(2);
    if (!EPD_ReadBusy()) return INK_TIMEOUT;
    SSD16xx_WaitBusy(6000);
    return EPD_ReadBusy() ? INK_TIMEOUT : INK_PARTIAL;
}
#endif

void SSD16xx_Init(epd_model_t* epd) {
    EPD_Reset(true, 10);

    EPD_WriteCmd(SSD16xx_SW_RESET);
    SSD16xx_WaitBusy(200);

    EPD_Write(SSD16xx_BORDER_CTRL, 0x01);
    EPD_Write(SSD16xx_TSENSOR_CTRL, 0x80);

    SSD16xx_SetWindow(epd, 0, 0, epd->width, epd->height);
}

static void SSD16xx_Refresh(epd_model_t* epd) {
    EPD_Write(SSD16xx_DISP_CTRL1, epd->color == COLOR_BWR ? 0x80 : 0x40, 0x00);

    EPD_DEBUG("refresh begin");
    EPD_DEBUG("temperature: %d", SSD16xx_ReadTemp(epd));
    SSD16xx_Update(0xF7);
    SSD16xx_WaitBusy(UINT16_MAX);
    EPD_DEBUG("refresh end");
    SSD16xx_SetWindow(epd, 0, 0, epd->width, epd->height);  // DO NOT REMOVE!
}

void SSD16xx_Clear(epd_model_t* epd, bool refresh) {
    uint32_t ram_bytes = ((epd->width + 7) / 8) * epd->height;

    SSD16xx_SetWindow(epd, 0, 0, epd->width, epd->height);

    EPD_FillRAM(SSD16xx_WRITE_RAM1, 0xFF, ram_bytes);
    EPD_FillRAM(SSD16xx_WRITE_RAM2, 0xFF, ram_bytes);

    if (refresh) SSD16xx_Refresh(epd);
}

void SSD16xx_WriteImage(epd_model_t* epd, uint8_t* black, uint8_t* color, uint16_t x, uint16_t y, uint16_t w,
                        uint16_t h) {
    uint16_t wb = (w + 7) / 8;  // width bytes, bitmaps are padded
    x -= x % 8;                 // byte boundary
    w = wb * 8;                 // byte boundary
    if (x + w > epd->width || y + h > epd->height) return;

    SSD16xx_SetWindow(epd, x, y, w, h);
    EPD_WriteCmd(SSD16xx_WRITE_RAM1);
    for (uint16_t i = 0; i < h; i++) {
        for (uint16_t j = 0; j < w / 8; j++) EPD_WriteByte(black ? black[j + i * wb] : 0xFF);
    }
    EPD_WriteCmd(SSD16xx_WRITE_RAM2);
    for (uint16_t i = 0; i < h; i++) {
        for (uint16_t j = 0; j < w / 8; j++) {
            if (epd->color == COLOR_BWR)
                EPD_WriteByte(color ? color[j + i * wb] : 0xFF);
            else
                EPD_WriteByte(black[j + i * wb]);
        }
    }
}

void SSD16xx_WriteRam(epd_model_t* epd, bool begin, bool black, uint8_t* data, uint8_t len) {
    if (begin && black) SSD16xx_SetWindow(epd, 0, 0, epd->width, epd->height);
    if (begin) {
        if (epd->color == COLOR_BWR)
            EPD_WriteCmd(black ? SSD16xx_WRITE_RAM1 : SSD16xx_WRITE_RAM2);
        else
            EPD_WriteCmd(SSD16xx_WRITE_RAM1);
    }
    EPD_WriteData(data, len);
}

void SSD16xx_Sleep(epd_model_t* epd) {
    EPD_Write(SSD16xx_SLEEP_MODE, 0x01);
    delay(100);
}

static const epd_driver_t epd_drv_ssd16xx = {
    .init = SSD16xx_Init,
    .clear = SSD16xx_Clear,
    .write_image = SSD16xx_WriteImage,
    .write_ram = SSD16xx_WriteRam,
    .refresh = SSD16xx_Refresh,
    .sleep = SSD16xx_Sleep,
    .read_temp = SSD16xx_ReadTemp,
    .read_busy = SSD16xx_ReadBusy,
};

// HINK-E029A14-A1, native portrait RAM. Landscape rotation is in the GUI.
const epd_model_t epd_hink_029_bwr = {HINK_029_BWR, COLOR_BWR, &epd_drv_ssd16xx, DRV_IC_SSD1619, 128, 296};
// SSD1619 400x300 Black/White/Red
const epd_model_t epd_ssd1619_420_bwr = {SSD1619_420_BWR, COLOR_BWR, &epd_drv_ssd16xx, DRV_IC_SSD1619, 400, 300};
// SSD1619 400x300 Black/White
const epd_model_t epd_ssd1619_420_bw = {SSD1619_420_BW, COLOR_BW, &epd_drv_ssd16xx, DRV_IC_SSD1619, 400, 300};
// SSD1677 880x528 Black/White/Red
const epd_model_t epd_ssd1677_750_bwr = {SSD1677_750_HD_BWR, COLOR_BWR, &epd_drv_ssd16xx, DRV_IC_SSD1677, 880, 528};
// SSD1677 880x528 Black/White
const epd_model_t epd_ssd1677_750_bw = {SSD1677_750_HD_BW, COLOR_BW, &epd_drv_ssd16xx, DRV_IC_SSD1677, 880, 528};
