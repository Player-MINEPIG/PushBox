"""Generate design walkthroughs from campaign replay data."""
from course_guides import SIDES, guide
import json
from check_course import ROOT, verify

DOCS=ROOT.parents[2]/"Docs"

EVENTS={"r":"翻入换相","p":"平移经过带滚压触点的换相地块","Q":"磁引","C":"逆时针转座","~":"速滑","B":"制动","T":"顶面推进器翻到侧面","g":"滑过换相地块而不停","P":"推进","R":"翻滚","Y":"回转","J":"跨隙","I":"冰道","!":"越带",
        "*":"点亮信标","+":"换相","a":"琥珀门","b":"蓝门","x":"熔丝","M":"改装地块",
        "S":"起点","d":"借道电梯","H":"横滚保留侧推","U":"顶面跨隙足随翻滚转向",
        "V":"横跨后保留侧推","c":"重访同一转座再转"}


def guide_terms(text):
    # Keep in-game labels intact while using GDD names in the design review.
    return (text.replace("装配台", "改装地块").replace("逆转座", "逆时针转座")
            .replace("翻滚换相台", "带滚压触点的换相地块").replace("换相台", "换相地块"))


def describe(pattern):
    return " → ".join(EVENTS[p] for p in pattern) or "无"


def walkthrough(row, hard):
    modules = {"1":"推进器", "2":"翻滚器", "3":"回转盘", "4":"跨隙足", "5":"磁引器", "6":"第二只推进器"}
    for stage in guide(row, hard):
        mounts = []
        for face, code in zip(SIDES[:4]+"顶底", stage["faces"], strict=True):
            if code:
                arrow = f"（箭头朝{code[1:]}）" if code[1:] else ""
                mounts.append(f"{face}面装{modules[code[0]]}{arrow}")
        yield f'**{guide_terms(stage["stop"])}**　' + "，".join(mounts)
        yield ""
        yield from (f"{i}. {guide_terms(step)}" for i, step in enumerate(stage["steps"], 1))
        yield ""


def main():
    rows = json.loads((ROOT/"Course.json").read_text(encoding="utf8"))
    results = verify(rows)
    lines = ["# 配对战役考点复核", "",
             "由 `Design/review_course.py` 生成。修改回放后，按[关卡制作流程](关卡实现与扩展.md)重新生成。每对关卡的设计意图和试玩标准见[困难关设计与验收](困难关设计与验收.md)。", "",
             "名称按[游戏设计文档](GDD.md)统一。示例与游戏内攻略共用装配和动作。上北下南，右东左西。安装面按当次改装时的世界朝向读，翻身后随方块转动。等待时间按 0.5× 速率计算，从上一次动作算起。", "",
             "前五章列出格点搜索找到的必要操作顺序，允许放宽停点和安装冲突。状态数只描述搜索范围。连续运动和第六章的高度、时机需用 UE 回放核对。", ""]
    for i, row in enumerate(rows):
        if not i or row["chapter"] != rows[i-1]["chapter"]:
            lines += ['## ' + row["chapter"], ""]
        # Quote the actual level title so designers can find it in the selector.
        lines += [f'### {row["n"]:02}　《{row["title"]}》', ""]
        if i < len(results):
            base, extra, ns, hs = results[i]
            lines += [f"两种难度都需要依次完成「{describe(base)}」。困难版还要求「{describe(extra)}」。普通和困难分别枚举 {ns}、{hs} 个状态。", ""]
        for hard, label in ((False, "普通"), (True, "困难")):
            lines += ["#### "+label+"示例", "", *walkthrough(row, hard)]
    (DOCS/"配对战役考点复核.md").write_text("\n".join(lines), encoding="utf8")


if __name__ == "__main__":
    main()
