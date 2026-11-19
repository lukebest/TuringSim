import marimo

__generated_with = "0.21.1"
app = marimo.App(width="full")

with app.setup:
    import matplotlib.pyplot as plt
    import matplotlib.markers as mmarkers
    import random

    # plt.rcParams.update(
    #     {
    #         "font.family": "sans-serif",
    #         "font.monospace": ["FantasqueSansM Nerd Font Mono"],
    #         "font.sans-serif": ["Fira Sans"],
    #     }
    # )
    plt.rcParams.update(
        {
            "font.family": "sans-serif",
            "font.monospace": ["FantasqueSansM Nerd Font Mono"],
            "font.sans-serif": ["DejaVu Sans"],
            "legend.fontsize": 12,
            "font.size": 14,
            "xtick.labelsize": 12,
            "ytick.labelsize": 12,
        }
    )

    import numpy as np

    import networkx as nx

    import os

    display_dict = {
        "CHIProtocol": "CHI Protocol",
        "WithUTurnRouters": "Topology With U-Turn Routers",
        "WithUTurnRoutersSplitRouters": "Topology With U-Turn Routers, Split Bridges",
        "WithoutUTurnRouters": "Topology Without U-Turn Routers",
        "permanentOldGraph": "Topology With U-Turn Routers",
        "permanentNewGraph": "New Topology",
        "DijkstraRouting": "Dijkstra Routing",
        "XYRouting": "XY Routing",
        "MinimumAverageArbiter": "Min. Avg. Arbiter (Permutation Iteration)",
        "MinimumAverageArbiterTestAllOptions": "Min. Avg. Arbiter (All, First)",
        "MinimumAverageArbiterTestAllOptionsChooseLast": "Min. Avg. Arbiter (All, Last)",
        "ESWNArbiter": "ESWN Arbiter",
        "totalCycles": "Total simulation cycles",
        "totalPackets": "Total packets in simulation",
        "deliveredPackets": "Total packets delivered",
        "averageNetworkLatency": "Average Network Latency",
        "minNetworkLatency": "Minimum Network Latency",
        "maxNetworkLatency": "Maximum Network Latency",
        "averagePacketLatency": "Average Packet Latency",
        "minPacketLatency": "Minimum Packet Latency",
        "maxPacketLatency": "Maximum Packet Latency",
        "averageInjectionDelay": "Average Injection Delay",
        "minInjectionDelay": "Minimum Injection Delay",
        "maxInjectionDelay": "Maximum Injection Delay",
        "Rate": "Injection Rate",
        # "averagePacketLatency": "Average Packet Latency per Source",
        "nodeUsage": "Node Usage (normalized by the node degree)",
        "edgeUsage": "Edge Usage",
        "packetLatency": "Average Packet Latency per Source",
        "packetLatencyPerSource": "Average Packet Latency per Source",
        "RateWithFixedPacketsGenerator": "Fixed Number of Packets, Fixed Generation Rate",
        "RateWithFixedCyclesGenerator": "Fixed Number of Cycles, Fixed Generation Rate",
        "DijkstraRoutingUpdateWeights": "Dijk. Rout., queue penalty",
        "ReqRepProtocol20011": "Read/Write",
        "ReqRepProtocol21001": "Control/Data",
        "ReqRepProtocol20101": "Req./Rsp.",
    }


    def compute_directional_display():
        for a in "ESWN":
            for b in "ESWN":
                for c in "ESWN":
                    for d in "ESWN":
                        target = a + b + c + d

                        found = True
                        for x in "ESWN":
                            if x not in target:
                                found = False
                                break

                        if not found:
                            continue

                        display_dict[f"DirectionalArbiter{target}"] = (
                            f"Directional Arb. ({target})"
                        )


    compute_directional_display()


    def display(value, custom_dict={}):
        if value in custom_dict:
            return custom_dict[value]

        dijkrouupwei = "DijkstraRoutingUpdateWeights"
        if dijkrouupwei in value and len(dijkrouupwei) != len(value):
            dist = int(value[len(dijkrouupwei) :])
            return f"Dijk., dist. {dist}"

        rProb = "RateWithFixedPacketsReadProbabilityGenerator"
        if rProb in value:
            prob = float(value.split("-")[1])
            return (
                display_dict["RateWithFixedPacketsGenerator"]
                + f", {prob:.2} Read Prob."
            )

        if value in display_dict:
            return display_dict[value]
        if "Packets" in value:
            return f"{int(value.split('P')[0]):,}" + " packets"
        if "Rate" in value:
            return "Rate " + value.split("e")[1]
        return value


    unit_dict = {
        "totalCycles": "cycles",
        "totalPackets": "packets",
        "deliveredPackets": "packets",
        "averageNetworkLatency": "cycles",
        "minNetworkLatency": "cycles",
        "maxNetworkLatency": "cycles",
        "averagePacketLatency": "cycles",
        "minPacketLatency": "cycles",
        "maxPacketLatency": "cycles",
        "averageInjectionDelay": "cycles",
        "minInjectionDelay": "cycles",
        "maxInjectionDelay": "cycles",
        "Rate": "pkt/node/cycle",
    }


    def unit(x):
        if x in unit_dict:
            return f" ({unit_dict[x]})"
        return ""


    type_color = {
        "LargeRouter": "seagreen",
        "LargeRouterLeft": "seagreen",
        "LargeRouterRight": "seagreen",
        "SmallRouter": "mediumseagreen",
        "UTurnRouter": "lightcoral",
        "MemoryController": "lightskyblue",
        "MeshMC": "lightskyblue",
        "Core": "orange",
        "MeshCore": "orange",
        "UB": "grey",
        "Dummy": "grey",
    }


    all_values = [
        "totalCycles",
        "totalPackets",
        "deliveredPackets",
        "averageNetworkLatency",
        "minNetworkLatency",
        "maxNetworkLatency",
        "averagePacketLatency",
        "minPacketLatency",
        "maxPacketLatency",
        "averageInjectionDelay",
        "minInjectionDelay",
        "maxInjectionDelay",
    ]


    def cfg():
        return {
            "pltfn": {},
            "horizontal_plot_proportion": 0.8,
            "vertical_plot_proportion": 0.88,
            "ncols": 1,
            "display_dict": {},
            "style" : {},
            "filter" : [],
            "use_labels" : True,
            # "figs_resolution": (10, 5),
            "figs_resolution": (32 / 2.54, 16 / 2.54),
        }


    marker = []


    def setup_marker():
        for x in list(mmarkers.MarkerStyle.markers.keys()):
            if x not in [
                None,
                "None",
                "none",
                " ",
                "",
                ",",
                ".",
            ]:
                marker.append(x)


    setup_marker()


    def in_heatmap_file(value):
        if "_" not in value:
            return False
        value = value.split("_")[1]
        assert value in ["nodeUsage", "edgeUsage", "packetLatencyPerSource"]
        return True


    def heatmap_uses_edges(value):
        return value in ["edgeUsage", "edgeUsage0", "edgeUsage1"]


    class G:
        def __init__(self):
            self.n = 0
            self.coordinates = []
            self.g = nx.Graph()
            self.node_type = []
            self.max_y = 0
            self.max_x = 0


@app.cell
def _():
    for x in marker:
        print(x)
    return


@app.function
def parse_noc_heatmap_maximum_value_one_repeat(file, value):

    maxi = 0
    with open(file, "r") as f:
        capture = False
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line[0] == "#":
                continue
            line = line.split(" ")

            if line[0] == "Value":
                capture = value in line[1]
                continue

            if not capture:
                continue

            if line[0] == "Node":
                maxi = max(maxi, float(line[2]))
            elif line[0] == "Edge":
                maxi = max(maxi, float(line[3]))

    return maxi


@app.function
def parse_noc_heatmap_average_value_one_repeat(file, value):

    sumi = 0
    counter = 0
    with open(file, "r") as f:
        capture = False
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line[0] == "#":
                continue
            line = line.split(" ")

            if line[0] == "Value":
                capture = value in line[1]
                continue

            if not capture:
                continue

            if line[0] == "Node":
                sumi += float(line[2])
                counter += 1
            elif line[0] == "Edge":
                sumi += float(line[3])
                counter += 1

    return sumi / counter


@app.function
def parse_noc_value(file, value):
    with open(file, "r") as f:
        for line in f:
            line = line.split(" ")
            if value == line[0]:
                return float(line[1])
    raise ValueError(f"Value {value} not found in file")


@app.function
def parse_noc_heatmap_average_value(basefile, repeats, value):
    sum = 0
    for repeat in repeats:
        file = f"{basefile}_Repeat{repeat}"
        sum += parse_noc_heatmap_average_value_one_repeat(file, value)
    return sum / len(repeats)


@app.function
def parse_noc_heatmap_maximum_value(basefile, repeats, value):
    maxi = 0
    for repeat in repeats:
        file = f"{basefile}_Repeat{repeat}"
        maxi = max(
            maxi, parse_noc_heatmap_maximum_value_one_repeat(file, value)
        )
    return maxi


@app.function
def parse_noc_average_value(basefile, repeats, value):
    sum = 0
    for repeat in repeats:
        file = f"{basefile}_Repeat{repeat}"
        sum += parse_noc_value(file, value)
    return sum / len(repeats)


@app.function
def get_noc_heatmap_data(basefile, rates, repeats, value):
    merging, value = value.split("_")
    line = []
    for rate in rates:
        file = f"{basefile}_Rate{rate:.2f}"
        if merging == "average":
            result = parse_noc_heatmap_average_value(file, repeats, value)
        elif merging == "max":
            result = parse_noc_heatmap_maximum_value(file, repeats, value)
        line.append((rate, result))
    return line


@app.function
def get_noc_basefile_data(basefile, rates, repeats, value):

    line = []
    for rate in rates:
        file = f"{basefile}_Rate{rate:.2f}"
        result = parse_noc_average_value(file, repeats, value)
        line.append((rate, result))
    return line


@app.function
def get_noc_file_parameters(file):
    file = file.split("_")[1:]

    return (
        file[0],
        file[1],
        file[2],
        file[3],
        "_".join(file[4:-2]),
        float(file[-2][4:]),
        file[-1],
    )


@app.function
def get_noc_parameters(results_directory):
    prots = set()
    gs = set()
    algos = set()
    arbs = set()
    gens = set()
    rates = set()
    repeats = set()

    for file in os.listdir(results_directory):
        if "statistics" not in file:
            continue

        prot, g, algo, arb, gen, rate, repeat = get_noc_file_parameters(file)

        prots.add(prot)
        gs.add(g)
        algos.add(algo)
        arbs.add(arb)
        gens.add(gen)
        rates.add(rate)
        repeats.add(repeat)

    prots = list(sorted(prots))
    gs = list(sorted(gs))
    algos = list(sorted(algos))
    arbs = list(sorted(arbs))
    gens = list(sorted(gens))

    rates = list(sorted(rates))

    repeats = range(len(repeats))

    return prots, gs, algos, arbs, gens, rates, repeats


@app.function
def init_hookframe(pltcfg, value, title=None, subtitle=None):
    fig = plt.figure()

    # ax = fig.add_axes(
    #     [
    #         0.1,
    #         0.1,
    #         pltcfg["horizontal_plot_proportion"] * 0.8,
    #         pltcfg["vertical_plot_proportion"] * 0.85,
    #     ]
    # )

    # ax = fig.add_axes(
    #     [
    #         0.1,
    #         0.1,
    #         0.8,
    #         0.85,
    #     ]
    # )
    ax = fig.add_subplot(1, 1, 1)

    ax_leg = None
    # ax_leg = fig.add_axes(
    #     [
    #         0.1 + pltcfg["horizontal_plot_proportion"] * 0.8,
    #         0.1,
    #         (1 - pltcfg["horizontal_plot_proportion"]) * 0.8,
    #         pltcfg["vertical_plot_proportion"] * 0.85,
    #     ]
    # )
    # ax_leg.axis("off")

    plot_lines = []

    # ax.grid(True, linestyle="--", color="gray", alpha=0.2)
    ax.set_xlim(0, 1)
    ax.set_xticks([i / 10 for i in range(0, 11)])

    cdict = pltcfg["display_dict"]

    ax.set_xlabel(f"{display('Rate', cdict)}{unit('Rate')}")
    ax.set_ylabel(f"{display(value, cdict)}{unit(value)}")

    if "figs_resolution" in pltcfg:
        fig.set_size_inches(
            pltcfg["figs_resolution"][0], pltcfg["figs_resolution"][1]
        )

    if "title" in pltcfg:
        title = pltcfg["title"]
    elif title == None:
        title = display(value, cdict)

    # fig.text(0.5, 1, title, ha="center", va="top", fontsize=20)

    if "subtitle" in pltcfg:
        subtitle = pltcfg["subtitle"]

    # if subtitle != None:
    #     fig.text(
    #         0.5,
    #         0.94,
    #         subtitle,
    #         ha="center",
    #         va="top",
    #         fontsize=12,
    #         color="gray",
    #     )

    if "pltfn" in pltcfg and value in pltcfg["pltfn"]:
        pltcfg["pltfn"][value](fig, ax)

    return {
        "fig": fig,
        "ax": ax,
        "ax_leg": ax_leg,
        "plot_lines": plot_lines,
    }


@app.function
def init_hook(pltcfg, values):
    hook = {}
    for value in values:
        hook[value] = init_hookframe(pltcfg, value)
    return hook


@app.function
def init_noc_hookframe(results_directory, value, pltcfg):
    prots, gs, algos, arbs, gens, rates, repeats = get_noc_parameters(
        results_directory
    )

    cdict = pltcfg["display_dict"]

    subtitle1 = []
    subtitle1 += [display(prots[0], cdict)] if len(prots) == 1 else []
    subtitle1 += [display(gs[0], cdict)] if len(gs) == 1 else []
    subtitle1 += [display(algos[0], cdict)] if len(algos) == 1 else []
    subtitle1 += [display(arbs[0], cdict)] if len(arbs) == 1 else []
    subtitle1 = " | ".join(subtitle1)

    subtitle2 = []
    subtitle2 += (
        [display(x, cdict) for x in gens[0].split("_")]
        if len(gens) == 1
        else []
    )
    subtitle2 = " | ".join(subtitle2)

    subtitle = subtitle1 + "\n" + subtitle2

    title = display(value, cdict)
    return  init_hookframe(pltcfg, value, title, subtitle)


@app.function
def init_noc_hook(results_directory, values, pltcfg):

    prots, gs, algos, arbs, gens, rates, repeats = get_noc_parameters(
        results_directory
    )

    cdict = pltcfg["display_dict"]

    subtitle1 = []
    subtitle1 += [display(prots[0], cdict)] if len(prots) == 1 else []
    subtitle1 += [display(gs[0], cdict)] if len(gs) == 1 else []
    subtitle1 += [display(algos[0], cdict)] if len(algos) == 1 else []
    subtitle1 += [display(arbs[0], cdict)] if len(arbs) == 1 else []
    subtitle1 = " | ".join(subtitle1)

    subtitle2 = []
    subtitle2 += (
        [display(x, cdict) for x in gens[0].split("_")]
        if len(gens) == 1
        else []
    )
    subtitle2 = " | ".join(subtitle2)

    subtitle = subtitle1 + "\n" + subtitle2

    hook = {}

    for value in values:
        title = display(value, cdict)
        hook[value] = init_hookframe(pltcfg, value, title, subtitle)

    return hook


@app.function
def get_noc_dir_lines(results_directory, value, pltcfg):

    prots, gs, algos, arbs, gens, rates, repeats = get_noc_parameters(
        results_directory
    )

    cdict = pltcfg["display_dict"]

    lines = []

    for prot in prots:
        for g in gs:
            for algo in algos:
                for arb in arbs:
                    for gen in gens:

                        line = {}
                        if in_heatmap_file(value):
                            basefile = "_".join(
                                ["heatmap", prot, g, algo, arb, gen]
                            )
                            basefile = os.path.join(
                                results_directory, basefile
                            )

                            line["data"] = get_noc_heatmap_data(
                                basefile, rates, repeats, value
                            )
                        else:
                            basefile = "_".join(
                                ["statistics", prot, g, algo, arb, gen]
                            )
                            basefile = os.path.join(
                                results_directory, basefile
                            )

                            line["data"] = get_noc_basefile_data(
                                basefile, rates, repeats, value
                            )
                            
                        if any([x in basefile for x in pltcfg["filter"]]):
                            continue

                        label = []
                        label += (
                            [display(prot, cdict)] if len(prots) > 1 else []
                        )
                        label += [display(g, cdict)] if len(gs) > 1 else []
                        label += (
                            [display(algo, cdict)] if len(algos) > 1 else []
                        )
                        label += [display(arb, cdict)] if len(arbs) > 1 else []
                        label = ", ".join(label)

                        line["label"] = label

                        lines.append(line)

    return lines


@app.function
def add_line_to_hookframe(line, hookframe, pltcfg, style):

    ax = hookframe["ax"]
    fig = hookframe["fig"]
    ax_leg = hookframe["ax_leg"]
    plot_lines = hookframe["plot_lines"]

    tmp_style = style.copy()
    if "marker" not in style:
        tmp_style["marker"] = marker[len(plot_lines) % len(marker)]
    
    plot_lines += ax.plot(
        *zip(*line["data"]),
        label=line["label"],
        **tmp_style,
    )

    # BEFORE: ax_leg instead of ax
    if pltcfg["use_labels"]:
        ax.legend(
            handles=plot_lines,
            # loc="upper left",
            loc="lower center",
            bbox_to_anchor=(0, 1.02, 1, 0.1),
            ncol=2,
            # frameon=False,
            frameon=True,
            fancybox=False,
            shadow=False,
            edgecolor="black",
            mode="expand",
            borderaxespad=0,
            ncols=pltcfg["ncols"],
        )


@app.function
def merge_into_hookframe(main_hf, hf, pltcfg, label_prefix=None, style={}):
    for plotline in hf["plot_lines"]:
        line = {}
        line["data"] = zip(*plotline.get_data())
        line["label"] = plotline.get_label()
        if label_prefix != None:
            line["label"] = label_prefix + " " + line["label"]

        tmp_style = style.copy()
        if "color" not in tmp_style:
            tmp_style["color"] = plotline.get_color()
        if "marker" not in tmp_style:
            tmp_style["marker"] = plotline.get_marker()
        if "linestyle" not in tmp_style:
            tmp_style["linestyle"] = plotline.get_linestyle()
        if "markersize" not in tmp_style:
            tmp_style["markersize"] = plotline.get_markersize()
        
        add_line_to_hookframe(line, main_hf, pltcfg, tmp_style)


@app.function
def add_noc_dir_to_hook(results_directory, pltcfg, hook, label_prefix=None):

    for value in hook:
        lines = get_noc_dir_lines(results_directory, value, pltcfg)

        if label_prefix != None:
            for line in lines:
                line["label"] = label_prefix + " " + line["label"]

        style = {}
        if value in pltcfg["style"]:
            style = pltcfg["style"][value]
        for line in lines:
            add_line_to_hookframe(line, hook[value], pltcfg, style)


@app.function
def add_bum_dir_to_hook(results_directory, pltcfg, hook, label):

    for value in hook:
        data = []

        for file in os.listdir(results_directory):
            if "Config" not in file:
                continue

            inj = float(file.split("_")[4][3:])

            file = os.path.join(results_directory, file)

            with open(file) as f:
                for line in f:
                    if "avg_tot" in line:
                        net_lat = float(
                            [x.strip() for x in line.split("|")][1]
                        )
                        data.append((inj, net_lat))

        data = sorted(data)

        line = {}
        line["data"] = data
        line["label"] = label

        style = {}
        if value in pltcfg["style"]:
            style = pltcfg["style"][value]
        add_line_to_hookframe(line, hook[value], pltcfg, style)


@app.function
def plot_noc_dir(results_directory, values, pltcfg):
    hook = init_noc_hook(results_directory, values, pltcfg)
    add_noc_dir_to_hook(results_directory, pltcfg, hook)
    return hook


@app.function
def get_old_graph(file):

    g = G()
    g.g = nx.Graph()

    with open(file) as f:
        lines = []
        for line in f:
            lines.append(line)

        g.n, g.max_y, g.max_x = map(int, lines[0].split())
        g.max_y *= 2
        g.max_x *= 2
        g.coordinates = [None for i in range(g.n)]
        g.node_type = [None for i in range(g.n)]

        node_mode = False
        link_mode = False
        for line in lines[1:]:
            if "Nodes" in line:
                node_mode = True
                link_mode = False
                continue

            if "Links" in line:
                node_mode = False
                link_mode = True
                continue

            line = line.split()
            if not line:
                continue

            if node_mode:
                type, id, x, y, cycles, faulty, quadrant = line
                id = int(id)
                x = int(float(x) * 2)
                y = int(float(y) * 2)
                g.g.add_node(id)
                g.coordinates[id] = (y, x)
                g.node_type[id] = type
            elif link_mode:
                type, id, nfrom, nto, cycles, faulty = line
                nfrom = int(nfrom)
                nto = int(nto)
                g.g.add_edge(nfrom, nto)

    return g


@app.function
def get_bum_graph(file):
    with open(file) as f:
        g = G()
        g.g = nx.Graph()
        g.n = 0
        g.node_type = []
        g.coordinates = []

        rev_coords = {}

        type_conversion = {}
        type_conversion["UTURN"] = "UTurnRouter"
        type_conversion["BRIDGE"] = "LargeRouter"
        type_conversion["AIC"] = "Core"
        type_conversion["MC"] = "MemoryController"
        type_conversion["CHANNEL"] = "SmallRouter"

        lines = []
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line[0] == "#":
                continue
            line = line.split(",")

            lines.append(line)

            if line[0] == "DIMENSIONS":
                g.max_x, g.max_y = map(int, line[1:])
                continue

            if line[0] == "EDGE":
                continue

            x, y = map(int, line[:2])
            type = line[2]

            type = type_conversion[type]

            if x not in rev_coords:
                rev_coords[x] = {}
            if y not in rev_coords[x]:
                rev_coords[x][y] = {}

            rev_coords[x][y] = g.n
            g.g.add_node(g.n)
            g.n += 1
            g.node_type.append(type)
            g.coordinates.append((y, -x))

        for line in lines:
            if line[0] == "EDGE":
                x, y, newx, ny = map(int, line[1:5])
                n1 = rev_coords[x][y]
                n2 = rev_coords[newx][ny]
                g.g.add_edge(n1, n2)

        return g


@app.function
def get_heatmap_values(file, g):

    data = {}

    with open(file) as f:
        value = None

        for line in f:
            line = line.strip()
            if not line:
                continue
            if line[0] == "#":
                continue

            line = line.split()

            if line[0] == "Value":
                value = line[1]
                max_y = g.max_y
                max_x = g.max_x
                if heatmap_uses_edges(value):
                    max_y *= 4
                    max_y += 1
                    max_x *= 4
                    max_x += 1
                data[value] = np.full((max_y + 1, max_x + 1), np.nan)
            elif line[0] == "Node":
                nid = int(line[1])
                val = float(line[2])
                x, y = g.coordinates[nid]
                data[value][y][x] = val
            elif line[0] == "Edge":
                uid = int(line[1])
                vid = int(line[2])
                val = float(line[3])

                x1, y1 = g.coordinates[uid]
                x2, y2 = g.coordinates[vid]
                x1 *= 4
                y1 *= 4
                x2 *= 4
                y2 *= 4

                x = (x1 + x2) // 2
                y = (y1 + y2) // 2

                if x1 < x2:
                    y += 1
                if y1 < y2:
                    x += 1

                if x1 == x2:
                    assert np.isnan(data[value][y][x])
                    assert np.isnan(data[value][y+1][x])
                    data[value][y][x] = val
                    data[value][y+1][x] = val
                else:
                    assert np.isnan(data[value][y][x])
                    assert np.isnan(data[value][y][x+1])
                    data[value][y][x] = val
                    data[value][y][x+1] = val

    return data


@app.function
def draw_heatmap(file, g, subtitle=None):

    hook = {}
    packed_data = get_heatmap_values(file, g)

    old_coordinates = g.coordinates.copy()
    for value in packed_data:
        data = packed_data[value]

        fig = plt.figure()
        fig.set_dpi(300)

        # ax = fig.add_axes([0.01, 0.01, 0.98, 0.85])
        ax = fig.add_subplot(1, 1, 1)

        if heatmap_uses_edges(value):
            g.coordinates = [(4 * x + 0.5, 4 * y + 0.5) for (x, y) in g.coordinates]
        draw_graph(ax, g)
        g.coordinates = old_coordinates

        im = ax.imshow(data, zorder=2, cmap="YlOrRd")

        fig.colorbar(im, ax=ax)

        # fig.text(
        #     0.5,
        #     0.99,
        #     display(value),
        #     ha="center",
        #     va="top",
        #     fontsize=14,
        # )

        # if subtitle != None:
        #     fig.text(
        #         0.5,
        #         0.94,
        #         subtitle,
        #         ha="center",
        #         va="top",
        #         fontsize=9,
        #         color="gray",
        #     )

        hook[value] = {
            "fig": fig,
            "ax": ax,
        }

    return hook


@app.function
def draw_noc_heatmap(file, g):

    prot, g_desc, algo, arb, gen, rate, repeat = get_noc_file_parameters(
        os.path.basename(file)
    )
    gen = f"{gen}_Rate{rate}"

    subtitle1 = " | ".join([display(x) for x in [prot, g_desc, algo, arb]])
    subtitle2 = " | ".join([display(x) for x in gen.split("_")])
    subtitle = subtitle1 + "\n" + subtitle2

    return draw_heatmap(file, g, subtitle)


@app.function
def draw_graph_with_labels(ax, g, label):

    colors = [type_color[g.node_type[x]] for x in range(g.n)]

    # Get all connected components (sorted by size, largest first)
    components = sorted(nx.connected_components(g.g), key=len, reverse=True)

    # Extract a specific component as a subgraph (here, the largest)
    component_subgraph = g.g.subgraph(components[0])

    print(len(component_subgraph.nodes()))
    print(len(g.node_type))
    colors = [type_color[g.node_type[x]] for x in component_subgraph.nodes()]
    new_label = {x: label[x] for x in component_subgraph.nodes()}

    nx.draw(
        component_subgraph,
        g.coordinates,
        ax=ax,
        node_size=20,
        node_color=colors,
        edge_color="lightgrey",
        labels=new_label,
        font_size=3,
        alpha=0.3,
    )


@app.function
def parse_graph(file):
    """Read a topology file (format version 2, see the simulator README)."""
    g = G()
    default_role = None
    nodes, links = [], []
    with open(file) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line[0] == "#":
                continue

            kind, *fields = line.split()
            if kind == "default":
                scope, field = fields
                key, value = field.split("=", 1)
                if scope == "node" and key == "role":
                    default_role = value
            elif kind == "node":
                nodes.append(dict(field.split("=", 1) for field in fields))
            elif kind == "link":
                links.append(dict(field.split("=", 1) for field in fields))

    g.n = len(nodes)
    # x is drawn vertically and y horizontally, as before
    g.max_y = max(int(node["x"]) for node in nodes)
    g.max_x = max(int(node["y"]) for node in nodes)
    g.coordinates = [None for x in range(g.n)]
    g.node_type = [None for x in range(g.n)]
    for node in nodes:
        nid = int(node["id"])
        g.coordinates[nid] = (int(node["y"]), int(node["x"]))
        g.node_type[nid] = node.get("role", default_role)
    # Fixed order, so the result does not depend on how the file orders its
    # links (g.g is undirected: the last of two opposite links sets the label).
    order = {"east": 0, "north": 1, "west": 2, "south": 3}
    links.sort(key=lambda link: (int(link["from"]), order[link["direction"]]))
    for link in links:
        g.g.add_edge(int(link["from"]), int(link["to"]),
                     label=link["direction"].capitalize())
    return g


@app.function
def draw_graph(ax, g):

    colors = [type_color[g.node_type[x]] for x in range(g.n)]

    # Get all connected components (sorted by size, largest first)
    components = sorted(nx.connected_components(g.g), key=len, reverse=True)

    # Extract a specific component as a subgraph (here, the largest)
    component_subgraph = g.g.subgraph(components[0])

    print(len(component_subgraph.nodes()))
    print(len(g.node_type))
    colors = [type_color[g.node_type[x]] for x in component_subgraph.nodes()]

    print(g.coordinates)
    nx.draw(
        component_subgraph,
        g.coordinates,
        ax=ax,
        node_size=5,
        node_color=colors,
        edge_color="lightgrey",
        alpha=0.3,
    )


@app.cell
def _():
    def draw_new_graph_type(file):

        g = parse_graph(file)
        g.coordinates = [(x, -y) for (x, y) in g.coordinates]

        fig = plt.figure()
        fig.set_size_inches(g.max_x // 3, g.max_y // 3)
        fig.set_dpi(300)
        ax = fig.add_axes([0, 0, 1, 1])
        # ax.set_aspect(g.max_y / g.max_x)
        # fig.set_dpi(600)

        # destination = 444
        # destination = 732

        # dist = []
        # with open("scratch/newGraphPureDistances") as f:
        #     for line in f:
        #         dist.append(list(map(int, line.split())))

        draw_graph(ax, g)
        # draw_graph_with_labels(ax, g, [x for x in range(g.n)])  # Draws IDs
        # draw_graph_with_labels(ax, g, [dist[x][destination] for x in range(g.n)])
        # draw_graph_with_labels(ax, g, [g.coordinates[x][0] for x in range(g.n)])

        # fig.savefig("scratch/newGraph.png")
        # fig.savefig("scratch/3x2WithUTurnRouters.png", dpi=300)

        return fig


    # draw_new_graph_type("data/WithUTurnRoutersSplitRouters")
    # draw_new_graph_type("data/WithUTurnRouters")
    # draw_new_graph_type("data/3x2WithUTurnRouters")
    ls = [
        # draw_new_graph_type("data/Mesh12x12"),
        # draw_new_graph_type("data/Mesh11x11"),
        # draw_new_graph_type("data/Mesh10x10"),
        # draw_new_graph_type("data/Mesh9x9"),
        # draw_new_graph_type("data/Mesh8x8"),
        draw_new_graph_type("data/Mesh4x4"),
    ]
    import marimo as mo

    mo.vstack(ls)
    return


if __name__ == "__main__":
    app.run()
