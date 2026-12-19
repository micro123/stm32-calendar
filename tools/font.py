"""Rasterize only glyphs used by the 1024x600 calendar, at build time."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

def font_file(name):
    # Both Arch and Ubuntu package the same fonts under different subdirectories.
    match = next(Path('/usr/share/fonts').rglob(name), None)
    if match is None:
        sys.exit(f'Missing font {name}. Install WenQuanYi Micro Hei and DejaVu Sans/Serif.')
    return str(match)


zh = font_file('wqy-microhei.ttc')
roman = font_file('DejaVuSans.ttf')
serif = font_file('DejaVuSerif.ttf')
num = '0123456789'
ascii_chars = ''.join(chr(c) for c in range(32, 127))
dates = '初一二三四五六七八九十廿正冬腊月闰'
special = '除夕春节元宵端午七中秋重阳腊八旦劳动国庆小寒大立雨水惊蛰分清明谷夏满芒种至暑处白露霜降雪冬'
year = '甲乙丙丁戊己庚辛壬癸子丑寅卯辰巳午未申酉戌亥鼠牛虎兔龙蛇马羊猴鸡狗猪年'
# Chinese event titles are limited to glyphs shipped in the 18 px sparse font.
events = ('生日纪念会议聚会旅行体检复查还贷缴费考试出差休息上班领证婚礼满月乔迁毕业'
          '聚餐值班加班发工资搬家看病开学放假倒计时提醒买药运动读书电影约会拜访'
          '父母孩子朋友无日程关闭闹钟起床睡觉吃药')
styles = {
    18: ascii_chars + dates + special + '日待校时回今天距管理上一页下一页删除完成撤销待办暂秒视图近期共条未个切换' + events,
    24: dates + year + '星期日农历设置与管理日程闹钟待办亮度熄屏提醒近期历背光开关详情',
    32: num + '年月:闹钟提醒纪念日设置与管理历待办程',
    29: num, 46: num + ':-', 118: num
}

# A sparse LVGL font for each style. All fonts share a single A8 bitmap array.
with open(sys.argv[1], 'w') as out:
    out.write('static const uint8_t masks[] = {\n')
    fonts = {}
    offset = 0
    for size, chars in styles.items():
        fonts[size] = glyphs = []
        for char in sorted(set(chars)):
            path = zh if ord(char) > 127 else (serif if size == 118 else roman)
            font = ImageFont.truetype(path, size)
            left, top, right, bottom = font.getbbox(char)
            w, h = right - left, bottom - top
            if h < 1:
                h = 1
            mask = Image.new('L', (w, h))
            ImageDraw.Draw(mask).text((-left, -top), char, fill=255, font=font)
            glyphs.append((ord(char), offset, w, h))
            raw = mask.tobytes()
            for j in range(0, len(raw), 40):
                out.write(','.join(map(str, raw[j:j+40])) + ',\n')
            offset += len(raw)
    out.write('};\n')
    for size, glyphs in fonts.items():
        line = max(size, max(g[3] for g in glyphs))
        first, last = glyphs[0][0], glyphs[-1][0]
        out.write(f'static const lv_font_fmt_txt_glyph_dsc_t desc{size}[] = {{ {{0}},\n')
        for code, index, w, h in glyphs:
            out.write(f'{{.bitmap_index={index},.adv_w={w*16},.box_w={w},.box_h={h},'
                      f'.ofs_y={(line-h)//2}}},\n')
        out.write('};\n')
        offsets = ','.join(str(g[0] - first) for g in glyphs)
        out.write(f'''
static const uint16_t chars{size}[] = {{{offsets}}};
static const lv_font_fmt_txt_cmap_t map{size} = {{
    .range_start={first}, .range_length={last-first+1}, .glyph_id_start=1,
    .unicode_list=chars{size}, .list_length={len(glyphs)}, .type=LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
}};
static const lv_font_fmt_txt_dsc_t data{size} = {{
    .glyph_bitmap=masks, .glyph_dsc=desc{size}, .cmaps=&map{size}, .cmap_num=1, .bpp=8
}};
static const lv_font_t font{size} = {{
    .get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,
    .line_height={line}, .static_bitmap=1, .dsc=&data{size}
}};
''')
