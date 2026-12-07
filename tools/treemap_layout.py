"""Shared geometry and colors for the interactive treemap and README image."""

PALETTE = {
    "unnamed": "#e4e4e1",
    "unlinked": "#ebe2b9",
    "linked": "#1f5f4b",
}


def layout(weights):
    items = [(index, weight) for index, weight in enumerate(weights) if weight > 0]
    if not items:
        return []
    scale = 2 / sum(weight for _, weight in items)
    prefix = [0]
    for _, weight in items:
        prefix.append(prefix[-1] + weight * scale)
    result = []

    def split(lo, hi, x, y, width, height):
        if hi - lo == 1:
            result.append([items[lo][0], *[round(n * 500, 6) for n in (x, y, width, height)]])
            return
        value = prefix[hi] - prefix[lo]
        target = prefix[lo] + value / 2
        a, b = lo, hi - 1
        while a < b:
            mid = (a + b) // 2
            if prefix[mid + 1] > target:
                b = mid
            else:
                a = mid + 1
        mid = max(a, lo + 1)
        left = prefix[mid] - prefix[lo]
        if width > height:
            cut = width * left / value
            split(lo, mid, x, y, cut, height)
            split(mid, hi, x + cut, y, width - cut, height)
        else:
            cut = height * left / value
            split(lo, mid, x, y, width, cut)
            split(mid, hi, x, y + cut, width, height - cut)

    split(0, len(items), 0, 0, 2, 1)
    return result


def unit_color(unit):
    if unit["status"] == "auto":
        return PALETTE["unnamed"]
    if unit["status"] == "linked":
        return PALETTE["linked"]
    return PALETTE["unlinked"]


def prepare(payload):
    for version in payload["versions"]:
        units = version["units"]
        groups = dict.fromkeys(unit["group"] for unit in units)
        version["layouts"] = {"all": layout(unit["code"] for unit in units)}
        for group in groups:
            version["layouts"][group] = layout(unit["code"] if unit["group"] == group else 0 for unit in units)
        for unit in units:
            unit["color"] = unit_color(unit)
            unit["function_map"] = layout(function[2] for function in unit["funcs"])
            columns = 4 if unit.get("code_match") is not None else 3
            unit["funcs"] = [function[:columns] for function in unit["funcs"]]
