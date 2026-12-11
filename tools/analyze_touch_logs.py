"""Summarize bounded diagnostic captures; counts start at the driver's callback,
not at physical contact. Compare only captures with equivalent visible content.
"""
import argparse,json,re
from pathlib import Path

def summarize(path):
    text=re.sub(r'\x1b\[[0-9;]*m','',path.read_text(encoding='utf-8',errors='replace'))
    ui=[tuple(map(int,m)) for m in re.findall(r'UI: loops=(\d+) gap_max=(\d+)ms frames=(\d+) refresh_mean=(\d+)us refresh_max=(\d+)us',text)]
    inputs=[tuple(map(int,m)) for m in re.findall(r'Input: raw=(\d+)/(\d+) lvgl=(\d+)/(\d+) dispatch_max=(\d+)ms',text)]
    display=[tuple(map(int,m)) for m in re.findall(r'Display: flushes=(\d+) flush_mean=(\d+)us flush_max=(\d+)us pixels=(\d+) render_over_100ms=(\d+) render_over_250ms=(\d+)',text)]
    carousel=[int(m) for m in re.findall(r'Badge carousel: .*?max_gap=(\d+) ms',text)]
    renders=sum(row[2] for row in ui)
    render_us=sum(row[2]*row[3] for row in ui)
    result={'path':str(path),'windows':len(ui),'renders':renders,
      'render_mean_ms':round(render_us/renders/1000,2) if renders else None,
      'render_max_ms':round(max((row[4] for row in ui),default=0)/1000,2),
      'loop_gap_max_ms':max((row[1] for row in ui),default=0),
      'raw_presses':sum(row[0] for row in inputs),'raw_releases':sum(row[1] for row in inputs),
      'lvgl_presses':sum(row[2] for row in inputs),'lvgl_releases':sum(row[3] for row in inputs),
      'dispatch_max_ms':max((row[4] for row in inputs),default=0),
      'carousel_gap_max_ms':max(carousel,default=None),
      'audio_overflow_warnings':text.count('Not enough free bytes in ring buffer'),
      'errors':[line for line in text.splitlines() if '[E]' in line or 'assert failed' in line or 'Guru Meditation' in line]}
    if display:
        flushes=sum(row[0] for row in display)
        result.update(flushes=flushes,flush_mean_ms=round(sum(row[0]*row[1] for row in display)/flushes/1000,2) if flushes else None,
          flush_max_ms=round(max(row[2] for row in display)/1000,2),
          render_over_100ms=sum(row[4] for row in display),render_over_250ms=sum(row[5] for row in display))
    zones={}
    for name,frames,tasks,total,maximum,pixels,kind,kind_us in re.findall(
        r'Zone: name=(\w+) frames=(\d+) tasks=(\d+) total_us=(\d+) max_us=(\d+) pixels=(\d+) top=(\w+) top_us=(\d+)',text):
        zone=zones.setdefault(name,{'name':name,'frames':0,'tasks':0,'total_us':0,'max_us':0,'pixels':0,'dominant_kinds':set()})
        zone['frames']+=int(frames);zone['tasks']+=int(tasks);zone['total_us']+=int(total)
        zone['max_us']=max(zone['max_us'],int(maximum));zone['pixels']+=int(pixels);zone['dominant_kinds'].add(kind)
    if zones:
        total=sum(zone['total_us'] for zone in zones.values())
        for zone in zones.values():
            zone['profiled_share_pct']=round(zone['total_us']*100/total,2) if total else 0
            zone['dominant_kinds']=sorted(zone['dominant_kinds'])
        result['zones']=sorted(zones.values(),key=lambda zone:zone['total_us'],reverse=True)
    targets={}
    for name,pressed,released,clicked,lost,long,scroll,hold,held in re.findall(
        r'Target: name=(\w+) pressed=(\d+) released=(\d+) clicked=(\d+) lost=(\d+) long=(\d+) scroll=(\d+) hold_max_ms=(\d+) held=(\d+)',text):
        target=targets.setdefault(name,dict(pressed=0,released=0,clicked=0,lost=0,long=0,scroll=0,hold_max_ms=0,held=False))
        for key,value in zip(('pressed','released','clicked','lost','long','scroll'),(pressed,released,clicked,lost,long,scroll)):
            target[key]+=int(value)
        target['hold_max_ms']=max(target['hold_max_ms'],int(hold));target['held']=bool(int(held))
    if targets:result['targets']=targets
    hits=re.findall(r'Hit: climate=(\d+) badge=(\d+) other=(\d+) probe_us=(\d+)',text)
    if hits:
        totals=[sum(int(row[i]) for row in hits) for i in range(4)]
        result['hits']=dict(zip(('climate','badge','other','probe_overhead_us'),totals))
    loads=re.findall(r'Load: bytes=(\d+) open_ms=(\d+) download_ms=(\d+) decode_ms=(\d+) read_max_ms=(\d+) feed_max_ms=(\d+) success=(\d+)',text)
    if loads:
        names=('bytes','open_ms','download_ms','decode_ms','read_max_ms','feed_max_ms','success')
        result['artwork_loads']=[dict(zip(names,map(int,row))) for row in loads]
        result['artwork_summary']={'requests':len(loads),'successes':sum(int(row[6]) for row in loads),
          **{key:max(int(row[i]) for row in loads) for i,key in enumerate(names) if i in (1,2,3,4,5)}}
    return result

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs',nargs='+',type=Path)
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    result=[summarize(path) for path in args.logs]
    report=json.dumps(result,ensure_ascii=False,indent=2)
    if args.output:args.output.write_text(report,encoding='utf-8')
    print(report)
