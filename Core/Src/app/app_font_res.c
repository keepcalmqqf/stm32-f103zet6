#include "app_font_res.h"
#include "board_sram.h"
#include "board_w25q.h"

#include <string.h>

#define FONT_BANK_MAGIC      0x544E4657U  /* 'WFNT' little endian */
#define FONT_BANK_VERSION    1U
#define FONT_ENTRY_COUNT     2U
#define FONT_META_SIZE       (64U + FONT_ENTRY_COUNT * 64U)
#define FONT_INDEX_SLOT      0x00010000U  /* 64 KiB per font in external SRAM */
#define FONT_INDEX16_ADDR    ((uint8_t *)0x68000000U)
#define FONT_INDEX20_ADDR    ((uint8_t *)(0x68000000U + FONT_INDEX_SLOT))
#define FONT_SCRATCH_SIZE    256U

typedef struct
{
  const uint8_t *index;       /* unicode/gid pairs in external SRAM */
  uint32_t code_off;
  uint32_t code_len;
  uint32_t bitmap_off;
  uint32_t bitmap_len;
  uint32_t glyph_count;
  uint32_t bitmap_bytes;
  uint32_t adv_w;
  uint16_t cell_w;
  uint16_t cell_h;
  uint8_t bpp;
  uint8_t stride;
  bool ready;
} FontRes;

static FontRes s_res[FONT_ENTRY_COUNT];
static lv_font_t s_font16;
static lv_font_t s_font20;
static uint8_t s_scratch[FONT_SCRATCH_SIZE];
static bool s_ready;

static uint32_t ReadU32LE(const uint8_t *p)
{
  return ((uint32_t)p[0]) |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static uint16_t ReadU16LE(const uint8_t *p)
{
  return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
}

static uint32_t FindGlyph(const FontRes *res, uint32_t unicode)
{
  uint32_t low = 0U;
  uint32_t high = res->glyph_count;

  while (low < high)
  {
    uint32_t mid = low + (high - low) / 2U;
    uint32_t code = ReadU32LE(res->index + mid * 8U);

    if (code == unicode)
    {
      return ReadU32LE(res->index + mid * 8U + 4U);
    }
    if (code < unicode)
    {
      low = mid + 1U;
    }
    else
    {
      high = mid;
    }
  }
  return 0xFFFFFFFFU;
}

static bool FontGetGlyphDsc(const lv_font_t *font, lv_font_glyph_dsc_t *dsc_out,
                            uint32_t letter, uint32_t letter_next)
{
  const FontRes *res = (const FontRes *)font->dsc;

  LV_UNUSED(letter_next);
  if ((res == NULL) || (!res->ready))
  {
    return false;
  }

  uint32_t gid = FindGlyph(res, letter);
  if (gid == 0xFFFFFFFFU)
  {
    return false;
  }

  dsc_out->gid.index = gid + 1U;  /* 0 is reserved for "no glyph" */
  dsc_out->format = LV_FONT_GLYPH_FORMAT_A8;
  /* 资源里的 adv_w 是 cell*16 的 8.4 定点值；LVGL v9 的 dsc->adv_w 单位已经是像素 */
  dsc_out->adv_w = (uint16_t)(res->adv_w >> 4);
  dsc_out->box_w = res->cell_w;
  dsc_out->box_h = res->cell_h;
  dsc_out->ofs_x = 0;
  dsc_out->ofs_y = 0;
  dsc_out->stride = 0;
  dsc_out->entry = NULL;
  dsc_out->is_placeholder = 0;
  dsc_out->req_raw_bitmap = 0;
  return true;
}

static const void *FontGetGlyphBitmap(lv_font_glyph_dsc_t *g_dsc, lv_draw_buf_t *draw_buf)
{
  const lv_font_t *font = g_dsc->resolved_font;
  const FontRes *res = (font != NULL) ? (const FontRes *)font->dsc : NULL;

  if ((res == NULL) || (!res->ready) || (draw_buf == NULL) || (g_dsc->gid.index == 0U))
  {
    return NULL;
  }
  if (g_dsc->req_raw_bitmap)
  {
    return NULL;  /* this font is decoded into draw_buf, no static raw bitmap */
  }
  if (res->bitmap_bytes > sizeof(s_scratch))
  {
    return NULL;
  }

  uint32_t gid = g_dsc->gid.index - 1U;
  Board_W25Q_Read(res->bitmap_off + gid * res->bitmap_bytes, s_scratch, res->bitmap_bytes);

  uint8_t *out = draw_buf->data;
  uint32_t out_stride = lv_draw_buf_width_to_stride(res->cell_w, LV_COLOR_FORMAT_A8);

  for (uint32_t y = 0U; y < res->cell_h; y++)
  {
    for (uint32_t x = 0U; x < res->cell_w; x++)
    {
      uint8_t byte = s_scratch[y * res->stride + x / 2U];
      uint8_t nibble = (x % 2U == 0U) ? (uint8_t)(byte >> 4) : (uint8_t)(byte & 0x0FU);
      out[y * out_stride + x] = (uint8_t)(nibble * 17U);
    }
  }

  lv_draw_buf_flush_cache(draw_buf, NULL);
  return draw_buf;
}

static void FontReleaseGlyph(const lv_font_t *font, lv_font_glyph_dsc_t *g_dsc)
{
  LV_UNUSED(font);
  LV_UNUSED(g_dsc);
}

static void FontObjectInit(lv_font_t *font, FontRes *res, const lv_font_t *fallback)
{
  font->dsc = res;
  font->fallback = fallback;
  font->user_data = NULL;
  font->get_glyph_dsc = FontGetGlyphDsc;
  font->get_glyph_bitmap = FontGetGlyphBitmap;
  font->release_glyph = FontReleaseGlyph;
  font->line_height = (int32_t)res->cell_h + 4;
  font->base_line = 4;
  font->cap_height = res->cell_h;
  font->x_height = (int32_t)(res->cell_h * 3U / 4U);
  font->subpx = LV_FONT_SUBPX_NONE;
  font->kerning = LV_FONT_KERNING_NONE;
  font->static_bitmap = 0;
  font->underline_position = -2;
  font->underline_thickness = 1;
}

static bool ParseEntry(const uint8_t *meta, uint32_t index, FontRes *res,
                       uint16_t expected_cell, uint8_t expected_stride, uint8_t *sram)
{
  const uint8_t *entry = meta + 64U + index * 64U;

  res->code_off = ReadU32LE(entry + 0U);
  res->code_len = ReadU32LE(entry + 4U);
  res->bitmap_off = ReadU32LE(entry + 8U);
  res->bitmap_len = ReadU32LE(entry + 12U);
  res->cell_w = ReadU16LE(entry + 16U);
  res->cell_h = ReadU16LE(entry + 18U);
  res->bpp = entry[20U];
  res->stride = entry[21U];
  res->glyph_count = ReadU32LE(entry + 24U);
  res->adv_w = ReadU32LE(entry + 28U);

  if ((res->cell_w != expected_cell) || (res->cell_h != expected_cell) ||
      (res->bpp != 4U) || (res->stride != expected_stride) ||
      (res->glyph_count == 0U) || (res->glyph_count > (FONT_INDEX_SLOT / 8U)) ||
      (res->code_len != res->glyph_count * 8U))
  {
    return false;
  }

  res->bitmap_bytes = (uint32_t)res->stride * res->cell_h;
  if (res->bitmap_len != res->glyph_count * res->bitmap_bytes)
  {
    return false;
  }

  Board_W25Q_Read(res->code_off, sram, res->code_len);
  res->index = sram;
  res->ready = true;
  return true;
}

bool App_FontRes_Init(void)
{
  uint8_t meta[FONT_META_SIZE];

  memset(s_res, 0, sizeof(s_res));
  s_ready = false;
  Board_W25Q_Read(APP_FONT_BANK_ADDR, meta, sizeof(meta));

  if ((ReadU32LE(meta) != FONT_BANK_MAGIC) ||
      (ReadU32LE(meta + 4U) != FONT_BANK_VERSION) ||
      (ReadU32LE(meta + 12U) != FONT_ENTRY_COUNT))
  {
    return false;
  }

  uint32_t bank_size = ReadU32LE(meta + 8U);
  if ((bank_size == 0U) || (bank_size > APP_FONT_BANK_MAX_SIZE))
  {
    return false;
  }

  if (!ParseEntry(meta, 0U, &s_res[0], 16U, 8U, FONT_INDEX16_ADDR)) return false;
  if (!ParseEntry(meta, 1U, &s_res[1], 20U, 12U, FONT_INDEX20_ADDR)) return false;

  FontObjectInit(&s_font16, &s_res[0], &lv_font_montserrat_14);
  FontObjectInit(&s_font20, &s_res[1], &lv_font_montserrat_20);
  s_ready = true;
  return true;
}

bool App_FontRes_IsReady(void)
{
  return s_ready;
}

uint32_t App_FontRes_GlyphCount(void)
{
  return s_res[0].glyph_count;
}

const lv_font_t *App_FontRes_Get16(void)
{
  return s_ready ? &s_font16 : &lv_font_montserrat_14;
}

const lv_font_t *App_FontRes_Get20(void)
{
  return s_ready ? &s_font20 : &lv_font_montserrat_20;
}
