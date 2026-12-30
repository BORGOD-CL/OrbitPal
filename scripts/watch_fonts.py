"""Build with python watch_fonts.py /path/to/NotoSansSC-variable.ttf /path/to/lv_font_conv. Requires fonttools."""
import re,subprocess,sys,tempfile
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools import subset
from fontTools.varLib.instancer import instantiateVariableFont
root=Path(__file__).resolve().parents[1]
src=root/'firmware/src'
union=root/'scripts/font_generated_union.txt'
chars=set(union.read_text().strip())|set(chr(i) for i in range(32,127))
needed=set("°，概览任务语言系统未连接检查电脑查看日志定时失败空闲在线等待确认当前运行用时分钟同步激活长按切换表盘角色今日离线请向左右滑动返回个人设置显示锁定请求")
for p in [*src.glob('*.cpp'),*src.glob('watch_*.h'),*src.glob('ui_*.h')]:
    for literal in re.findall(r'"([^"\n]*)"',p.read_text()):
        needed.update(c for c in literal if '\u4e00'<=c<='\u9fff')
chars.update(needed)
ft=TTFont(sys.argv[1])
missing=needed-set(map(chr,ft.getBestCmap()))
assert not missing,missing
# Common simplified Chinese titles only need the compact 16px font.
titles={bytes([a,b]).decode('gb2312','ignore') for a in range(176,248) for b in range(161,255)}
sub=subset.Subsetter()
sub.populate(text=''.join(chars|titles))
sub.subset(ft)
instantiateVariableFont(ft,dict(wght=520),inplace=True)
symbols=''.join(sorted(chars))
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'WatchSC.ttf'
    ft.save(f)
    for px in (16,24,36):
        name=f'font_cjk_{px}.c'
        subprocess.run([str(Path(sys.argv[2]).resolve()),'--bpp','4','--size',str(px),'--font',f.name,'--symbols',''.join(sorted(chars|titles)) if px==16 else symbols if px!=36 else '待机运行中等待确认出错已离线空闲','--format','lvgl','--no-compress','--lv-include','lvgl.h','-o',name],cwd=d,check=True)
        (src/name).write_bytes((Path(d)/name).read_bytes())
union.write_text(symbols)
