"""Batch comparison for CCPD-style file names, Python 3.10+."""
import argparse
import csv
import hashlib
import html
import statistics
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path

PROVINCES = "皖沪津渝冀晋蒙辽吉黑苏浙京闽赣鲁豫鄂湘粤桂琼川贵云藏陕甘青宁新"
LETTERS = "ABCDEFGHJKLMNPQRSTUVWXYZ"
SYMBOLS = LETTERS + "0123456789"


def annotation(p):
    parts = p.stem.split("-")
    if len(parts) != 7:
        raise ValueError(f"缺少标注 {p.name}")
    box = list(map(int,parts[2].replace("_","&").split("&")))
    codes = list(map(int,parts[4].split("_")))
    if len(codes) not in (7,8) or min(codes)<0 or len(box)!=4 or box[2]<=box[0] or box[3]<=box[1]:
        raise ValueError(f"标注格式错误 {p.name}")
    banks = [PROVINCES, LETTERS]+[SYMBOLS]*(len(codes)-2)
    return "".join(bank[index] for bank,index in zip(banks,codes)),box


def iou(box,pred):
    a,b,c,d = box
    x,y,w,h = pred
    common = max(0,min(c,x+w)-max(a,x))*max(0,min(d,y+h)-max(b,y))
    return common/((c-a)*(d-b)+w*h-common)


def distance(a,b):
    costs = list(range(len(b)+1))
    for i,x in enumerate(a,1):
        row = [i]
        for j,y in enumerate(b,1):
            row.append(min(row[-1]+1,costs[j]+1,costs[j-1]+(x!=y)))
        costs = row
    return costs[-1]


def measure(exe,files,mode):
    with tempfile.TemporaryDirectory() as directory:
        listing,result = [Path(directory)/x for x in ("paths.txt","out.tsv")]
        listing.write_text("".join(str(p.resolve())+"\n" for p in files),encoding="utf8")
        subprocess.run([exe,"--batch",listing,result,mode],check=True)
        lines = result.read_text(encoding="utf8").splitlines()
    for p,line in zip(files,lines,strict=True):
        expected,box = annotation(p)
        status,x,y,w,h,ms,pred,scores = line.split("\t")
        overlap = iou(box,map(int,(x,y,w,h)))
        yield dict(mode=mode,scene=p.parent.name,sample=hashlib.sha256(p.read_bytes()).hexdigest(),
                   expected=expected,predicted=pred,status=status,iou=round(overlap,5),
                   located=int(overlap>=.5),exact=int(pred==expected),edits=distance(expected,pred),
                   ms=float(ms),scores=scores.strip())


def report(rows,output):
    output.mkdir(exist_ok=True,parents=True)
    with (output/"details.csv").open("w",encoding="utf-8-sig",newline="") as stream:
        writer = csv.DictWriter(stream,fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    groups = defaultdict(list)
    for r in rows:
        for scene in ("全部",r["scene"]):
            groups[r["mode"],scene].append(r)
    page = ["""<!doctype html><html lang="zh"><meta charset="utf-8">
    <title>PlateVision · 评测报告</title><style>
    body{max-width:1040px;margin:5vh auto;background:#102238;color:#eaf7ff;font:16px/1.6 system-ui;padding:20px}
    h1,summary{color:#70ead0}table{width:100%;border-collapse:collapse}
    td,th{text-align:left;border-bottom:1px solid #435568;padding:12px}
    summary{cursor:pointer;padding:18px 0}</style>
    <h1>PlateVision / 算法对比</h1><p>定位按 IoU ≥ 0.5 计，整牌要求完全一致。字符错误率包含漏检。</p>
    <table><tr><th>方案</th><th>场景</th><th>定位</th><th>整牌</th><th>字符错误率</th><th>中位耗时</th></tr>"""]
    for (mode,scene),group in groups.items():
        n = len(group)
        hits = sum(r["located"] for r in group)
        exact = sum(r["exact"] for r in group)
        cer = sum(r["edits"] for r in group)/sum(len(r["expected"]) for r in group)
        ms = statistics.median(r["ms"] for r in group)
        print(mode,scene,n,hits,exact,f"{cer:.2%}",round(ms,2))
        page.append(f'<tr><td>{mode}</td><td>{html.escape(scene)}</td><td>{hits}/{n}</td>'
                    f'<td>{exact}/{n} <meter value="{exact/n}"></meter></td><td>{cer:.2%}</td><td>{ms:.2f} ms</td></tr>')
    page.append("</table><details><summary>查看整牌未命中的样本</summary>")
    for r in rows:
        if not r["exact"]:
            page.append("<p>"+html.escape(f"{r['mode']} · {r['scene']} · {r['sample'][:10]} · {r['status']} · "
                                          f"{r['expected']} → {r['predicted'] or '未识别'} · IoU {r['iou']}")+"</p>")
    (output/"report.html").write_text("".join(page)+"</details></html>",encoding="utf8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("dataset",type=Path)
    parser.add_argument("--exe",type=Path,default=Path("x64/Release/PlateVision.exe"))
    parser.add_argument("--out",type=Path,default=Path("reports"))
    args = parser.parse_args()
    files = sorted(p for p in args.dataset.rglob("*") if p.suffix.lower() in {".jpg",".jpeg",".png"})
    if not files:
        parser.error("没有找到评测图片")
    for p in files:
        annotation(p)
    report([row for mode in ("fixed","adaptive") for row in measure(args.exe.resolve(),files,mode)],args.out)
