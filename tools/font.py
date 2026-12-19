"""Rasterize only glyphs used by the 1024x600 calendar, at build time."""
from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFont

zh = '/usr/share/fonts/wenquanyi/wqy-microhei/wqy-microhei.ttc'
roman = '/usr/share/fonts/TTF/DejaVuSans.ttf'
serif = '/usr/share/fonts/TTF/DejaVuSerif.ttf'
num = '0123456789'
dates = '初一二三四五六七八九十廿正冬腊月闰'
special = '除夕春节元宵端午七中秋重阳腊八旦劳动国庆小寒大立雨水惊蛰分清明谷夏满芒种至暑处白露霜降雪冬'
year = '甲乙丙丁戊己庚辛壬癸子丑寅卯辰巳午未申酉戌亥鼠牛虎兔龙蛇马羊猴鸡狗猪年'
styles = {
    18: dates + special + '日待校时回今天',
    24: dates + year + '星期日农历',
    32: num + '年月',
    29: num, 46: num + ':-', 118: num
}
with open(sys.argv[1], 'w') as out:
    out.write('static const unsigned char masks[] = {\n')
    info = []
    offset = 0
    for size, chars in styles.items():
        for char in sorted(set(chars)):
            path = zh if ord(char)>127 else (serif if size==118 else roman)
            font = ImageFont.truetype(path, size)
            box = font.getbbox(char)
            w,h = box[2]-box[0], box[3]-box[1]
            mask = Image.new('L', (w,h))
            ImageDraw.Draw(mask).text((-box[0],-box[1]),char,fill=255,font=font)
            key = int.from_bytes(char.encode(), 'big')
            info.append(f'{{{key},{offset},{size},{w},{h}}},')
            raw = mask.tobytes()
            for j in range(0,len(raw),40):
                out.write(','.join(map(str,raw[j:j+40]))+',\n')
            offset += len(raw)
    out.write('};\nstatic const struct glyph glyphs[] = {\n'+'\n'.join(info)+'\n};\n')
