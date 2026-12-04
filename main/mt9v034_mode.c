#include "mt9v034_mode.h"

#include <stdio.h>
#include "esp_log.h"
#include "mt9v034_i2c.h"

static const char *TAG = "mt9v034_mode";
static bool s_row_noise;

/* Full-resolution timing.  HBlank 200 / VBlank 32 (instead of the 61/4
 * minimum) trade about 20% of the frame rate for a stable DVP: at 61/4 the
 * last ~80 rows of a 752x480 frame drift horizontally because the GDMA has
 * only 25 pixel clocks (about 1 us) of horizontal blank to drain each line.
 * 200/32 leaves enough blanking per line and per frame, measured 50 fps on
 * the 24 MHz module. */
const mt9v034_mode_t mt9v034_mode_full = {
    .name = "full", .width = 752, .height = 480,
    .col_start = 1, .row_start = 4, .hblank = 200, .vblank = 32,
    .row_bin = 0, .exposure = 400, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_bin2 = {
    .name = "bin2", .width = 752, .height = 240,
    .col_start = 1, .row_start = 4, .hblank = 61, .vblank = 4,
    .row_bin = 1, .exposure = 200, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_bin4 = {
    .name = "bin4", .width = 752, .height = 120,
    .col_start = 1, .row_start = 4, .hblank = 61, .vblank = 4,
    .row_bin = 2, .exposure = 100, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_752x60 = {
    .name = "752x60", .width = 752, .height = 60,
    .col_start = 1, .row_start = 214, .hblank = 61, .vblank = 4,
    .row_bin = 0, .exposure = 50, .gain = 64,
};
/* HBlank 500 instead of the 314 minimum: at 314 (row time 690) the sensor's
 * VSY glitches (2..28 us intervals) and the GDMA loses frame sync, leaving
 * dma=0 while the sensor keeps running.  500 gives 112 fps and a stable
 * stream (measured 10 s, 0 drops). */
const mt9v034_mode_t mt9v034_mode_376x240 = {
    .name = "376x240", .width = 376, .height = 240,
    .col_start = 189, .row_start = 124, .hblank = 500, .vblank = 4,
    .row_bin = 0, .exposure = 200, .gain = 64,
};
/* HBlank 688 (row time 876) instead of the 502 minimum: at 502 the VSY
 * occasionally glitches (2 us intervals) and the GDMA stops, the same
 * failure seen on 376x240.  688 still allows 221 fps uncapped and a stable
 * 60 fps with capfps. */
const mt9v034_mode_t mt9v034_mode_188x120 = {
    .name = "188x120", .width = 188, .height = 120,
    .col_start = 283, .row_start = 184, .hblank = 688, .vblank = 4,
    .row_bin = 0, .exposure = 100, .gain = 64,
};
/* Full field of view at 1/4 x 1/4 resolution: 4x4 binning of the whole
 * 752x480 array.  Row bin 4 multiplies the frame rate; column bin 4 keeps
 * the full FOV but only slows the pixel output.  EXPERIMENTAL: on this
 * module the sensor's VSY timing in column-bin mode makes the LCD_CAM lose
 * frame sync, so the GDMA stops after a few frames (VSY keeps running).
 * Tested HBlank 91/96/128/200; 91..96 stall quickly, 128..200 run for a
 * few seconds and then stall.  Use bin4 (752x120) plus a 4-column software
 * average when a stable full-FOV 188x120 image is needed.
 * Row-noise correction is off in this preset because with column bin 4 the
 * 36 dark columns become 9, which no longer matches the capture layer's
 * fixed 36-column stride. */
const mt9v034_mode_t mt9v034_mode_188x120_bin4 = {
    .name = "188x120_bin4", .width = 188, .height = 120,
    .col_start = 1, .row_start = 4, .hblank = 128, .vblank = 4,
    .row_bin = 2, .col_bin = 2, .exposure = 100, .gain = 64,
};
/* Diagnostic 2x2 bin preset; same column-bin VSY/GDMA problem as above. */
const mt9v034_mode_t mt9v034_mode_376x240_bin2 = {
    .name = "376x240_bin2", .width = 376, .height = 240,
    .col_start = 1, .row_start = 4, .hblank = 100, .vblank = 4,
    .row_bin = 1, .col_bin = 1, .exposure = 100, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x60 = {
    .name = "80x60", .width = 80, .height = 60,
    .col_start = 337, .row_start = 214, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 50, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x30 = {
    .name = "80x30", .width = 80, .height = 30,
    .col_start = 337, .row_start = 229, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 28, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x15 = {
    .name = "80x15", .width = 80, .height = 15,
    .col_start = 337, .row_start = 236, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 15, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x8 = {
    .name = "80x8", .width = 80, .height = 8,
    .col_start = 337, .row_start = 240, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 8, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x4 = {
    .name = "80x4", .width = 80, .height = 4,
    .col_start = 337, .row_start = 242, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 4, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x2 = {
    .name = "80x2", .width = 80, .height = 2,
    .col_start = 337, .row_start = 243, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 2, .gain = 64,
};
const mt9v034_mode_t mt9v034_mode_80x1 = {
    .name = "80x1", .width = 80, .height = 1,
    .col_start = 337, .row_start = 243, .hblank = 610, .vblank = 4,
    .row_bin = 0, .exposure = 2, .gain = 64,
};

esp_err_t mt9v034_apply_mode(const mt9v034_mode_t *m)
{
    if (!m) {
        return ESP_ERR_INVALID_ARG;
    }
    if (m->width == 0 || m->height == 0 || m->width > 752 || m->height > 480 ||
        m->row_bin > 2 || m->col_bin > 2) {
        return ESP_ERR_INVALID_ARG;
    }
    if (((uint32_t)m->width << m->col_bin) > 752 ||
        ((uint32_t)m->height << m->row_bin) > 480) {
        return ESP_ERR_INVALID_ARG;
    }

    uint16_t read_mode = 0;
    esp_err_t err = mt9v034_read_reg(MT9V034_REG_READ_MODE_A, &read_mode);
    if (err != ESP_OK) {
        return err;
    }
    read_mode = (read_mode & ~0x000Fu) |
                (m->row_bin & 0x3) | ((m->col_bin & 0x3) << 2);
    /* Dark columns are only usable without column binning: after column
     * bin 2/4 the 36 dark columns become 18/9 and the DVP stride changes. */
    bool row_noise = s_row_noise && m->col_bin == 0;
    if (row_noise) {
        read_mode |= 0x0080;   /* Show Dark Columns: required by row noise corr. */
    } else {
        read_mode &= ~0x0080;
    }

    /* Manual exposure/gain: AEC and AGC must be off for R0x0B to be used. */
    if ((err = mt9v034_write_reg(MT9V034_REG_AEC_AGC_ENABLE, 0x0000)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_READ_MODE_A, read_mode)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(0x70, row_noise ? 0x0001 : 0x0000)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(0x71, 0x002A)) != ESP_OK) return err;

    uint16_t sensor_height = (uint16_t)(m->height << m->row_bin);
    uint16_t sensor_width = (uint16_t)(m->width << m->col_bin);
    if ((err = mt9v034_write_reg(MT9V034_REG_WINDOW_HEIGHT, sensor_height)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_WINDOW_WIDTH, sensor_width)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_COLUMN_START, m->col_start)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_ROW_START, m->row_start)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_HBLANK, m->hblank)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_VBLANK, m->vblank)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_SHUTTER_TOTAL, m->exposure)) != ESP_OK) return err;
    if ((err = mt9v034_write_reg(MT9V034_REG_ANALOG_GAIN, m->gain)) != ESP_OK) return err;

    uint16_t rb_rm = 0, rb_rn = 0;
    if ((err = mt9v034_read_reg(MT9V034_REG_READ_MODE_A, &rb_rm)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(0x70, &rb_rn)) != ESP_OK) return err;
    if (((rb_rm & 0x0080) != 0) != row_noise) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    if ((rb_rn & 0x0001) != (row_noise ? 1 : 0)) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    ESP_LOGI(TAG, "applied %s: %ux%u row_bin=%u col_bin=%u hblank=%u vblank=%u exp=%u gain=%u",
             m->name ? m->name : "?", m->width, m->height, m->row_bin, m->col_bin,
             m->hblank, m->vblank, m->exposure, m->gain);
    return ESP_OK;
}

esp_err_t mt9v034_read_mode(mt9v034_mode_t *m)
{
    if (!m) {
        return ESP_ERR_INVALID_ARG;
    }
    uint16_t height, width, col, row, hb, vb, rm, exp, gain;
    esp_err_t err;
    if ((err = mt9v034_read_reg(MT9V034_REG_READ_MODE_A, &rm)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_WINDOW_HEIGHT, &height)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_WINDOW_WIDTH, &width)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_COLUMN_START, &col)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_ROW_START, &row)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_HBLANK, &hb)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_VBLANK, &vb)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_SHUTTER_TOTAL, &exp)) != ESP_OK) return err;
    if ((err = mt9v034_read_reg(MT9V034_REG_ANALOG_GAIN, &gain)) != ESP_OK) return err;

    uint8_t row_bin = rm & 0x3;
    uint8_t col_bin = (rm >> 2) & 0x3;
    m->name = "read";
    m->width = width >> col_bin;
    m->height = height >> row_bin;
    m->col_start = col;
    m->row_start = row;
    m->hblank = hb;
    m->vblank = vb;
    m->row_bin = row_bin;
    m->col_bin = col_bin;
    m->exposure = exp;
    m->gain = gain;
    return ESP_OK;
}

void mt9v034_set_row_noise(bool enable)
{
    s_row_noise = enable;
}

void mt9v034_print_mode(const char *prefix, const mt9v034_mode_t *m)
{
    printf("%s name=%s out=%ux%u sensor=%ux%u start=(%u,%u) hblank=%u vblank=%u "
           "row_bin=%u col_bin=%u exp=%u gain=%u\n",
           prefix, m->name ? m->name : "?", m->width, m->height,
           (unsigned)(m->width << m->col_bin), (unsigned)(m->height << m->row_bin),
           m->col_start, m->row_start, m->hblank, m->vblank,
           m->row_bin, m->col_bin, m->exposure, m->gain);
}
