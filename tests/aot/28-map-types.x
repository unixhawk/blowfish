func summarize(items: Map_i64_string): Map_string_i64 {
    var out: Map_string_i64 = {
        "first": len(items[1]),
        "second": len(items[2])
    }
    return out
}

func get_one(m: Map_string_i64): i64 {
    return m["first"] + m["second"]
}

func make_counts(): Map_i64_string {
    var m: Map_i64_string = { 1: "red", 2: "green" }
    m[3] = "blue"
    return m
}

class Registry {
    data: Map_string_i64

    func add(key: string, value: i64): i64 {
        self.data[key] = value
        return self.data[key]
    }

    func get(key: string): i64 {
        return self.data[key]
    }
}

var colors = make_counts()
print("colors:", len(colors), colors[1], colors[2], colors[3], colors.has(3))

var summary = summarize(colors)
print("summary:", summary["first"], summary["second"], get_one(summary))

var ratios: Map_i64_f64 = { 1: 1.5, 2: 2.5 }
print("ratios:", ratios[1], ratios[2], len(ratios))

var flags: Map_bool_string = { true: "on", false: "off" }
print("flags:", flags[true], flags[false], flags.has(true))

var reg = Registry(data: { "one": 10, "two": 20 })
print("reg:", reg.get("one"), reg.get("two"), len(reg.data))
print("add:", reg.add("three", 30), len(reg.data))
print("has:", reg.data.has("three"), reg.data["three"])
reg.data["one"] = 11
print("set:", reg.get("one"))
reg.data = { "only": 7 }
print("replace:", len(reg.data), reg.get("only"), reg.data.has("two"))
