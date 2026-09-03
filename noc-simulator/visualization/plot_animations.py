import marimo

__generated_with = "0.21.1"
app = marimo.App(width="full")

with app.setup:
    import visualization_utils as utils
    from PIL import Image, ImageDraw
    import marimo as mo
    import os
    import matplotlib.colors as mcolor
    import subprocess
    import random

    dropdown_labels = [
        "Protocol",
        "Topology",
        "Algorithm",
        "Arbiter",
        "Generator",
        "Repeat",
    ]


@app.cell
def _():
    # results_directory = "output/results-491"
    # results_directory = "output/results-494"
    # results_directory = "output/results-523"
    # results_directory = "output/results-593"
    # results_directory = "implementingNewGraph/"
    results_directory = "output/results-842"
    # g = utils.parse_graph("data/3x2WithUTurnRouters")
    g = utils.parse_graph("data/3x2WithUTurnRouters")
    g.max_x *= 2
    g.max_y *= 2
    g.coordinates = [(2 * x, 2 * y) for (x, y) in g.coordinates]
    ffmpeg_prefix = "ffmpeg -r 2 -y -i"
    return ffmpeg_prefix, g, results_directory


@app.cell
def _(dropdown_list):
    mo.vstack(dropdown_list)
    return


@app.cell
def _():
    print(174124 - 172300)

    counter = 0
    with open("permanentNewGraph") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line[0] == "#":
                continue
            line = line.split()
            if line[0] == "EdgeLine":
                counter += 1
            if line[0] == "NodeLine" and (
                line[4] == "Core"
                or line[4] == "MemoryController"
                or line[4] == "Dummy"
                or line[4] == "UB"
            ):
                counter -= 2

    print(counter)
    return


@app.cell
def _(basename, draw_animation, follow_random_packet, g):
    # draw_animation(f"animation_{basename}", draw_function=follow_random_packet(g))
    # draw_animation(f"animation_{basename}", draw_function=follow_random_packet(g))
    # draw_animation(f"animation_{basename}", draw_function=draw_heat(g))
    # draw_animation(f"animation_{basename}")
    # draw_animation(f"animation_{basename}", draw_function=draw_from_source(558), max_cycles=20)
    # draw_animation(f"../../scratch/updateWeightsLoopAnimation", draw_function=follow_random_packet(g))
    # draw_animation(f"../../scratch/tiled_loop", draw_function=follow_random_packet(g))
    # draw_animation(f"../../scratch/tiled_loop", draw_function=follow_random_packet(g, 30))
    # draw_animation(f"../../scratch/tiled_loop", draw_function=draw_heat(g))
    # draw_animation(f"animation_{basename}", draw_function=draw_heat(g))
    draw_animation(f"animation_{basename}", draw_function=follow_random_packet(g))

    return


@app.cell
def _(results_directory):
    prots, gs, algos, arbs, trimmed_gens, rates, repeats = utils.get_noc_parameters(
        results_directory
    )
    gens = [f"{x}_Rate{y:.2f}" for x in trimmed_gens for y in rates]

    dropdown_list = [
        mo.ui.dropdown(ls, label=label, value=ls[0])
        for ls, label in zip(
            map(list, [prots, gs, algos, arbs, gens, repeats]), dropdown_labels
        )
    ]

    prot_down = dropdown_list[0]
    g_down = dropdown_list[1]
    algo_down = dropdown_list[2]
    arb_down = dropdown_list[3]
    gen_down = dropdown_list[4]
    repeat_down = dropdown_list[5]
    return (
        algo_down,
        arb_down,
        dropdown_list,
        g_down,
        gen_down,
        prot_down,
        repeat_down,
    )


@app.cell
def _(algo_down, arb_down, g_down, gen_down, prot_down, repeat_down):
    prot = prot_down.value
    g_desc = g_down.value
    algo = algo_down.value
    arb = arb_down.value
    gen = gen_down.value
    repeat = repeat_down.value

    basename = "_".join([prot, g_desc, algo, arb, gen, f"Repeat{repeat}"])
    return basename, prot


@app.cell
def _(g):
    # g = utils.parse_graph(os.path.join(results_directory, g_desc))
    # g = utils.parse_bum_graph(
    #   "../WSE-CongCong/topology_1x1_mu2_eh0x0_bu0_pa0_er0_f0.txt"
    #

    frames_per_cycle = 1
    packet_trail = 1
    border = 1
    scale = 10
    layer_delta = 0.25

    node_at = {}
    for node in range(g.n):
        x, y = g.coordinates[node]
        if x not in node_at:
            node_at[x] = {}
        node_at[x][y] = node

    new_coordinates = {}
    for node, coord in enumerate(g.coordinates):
        new_coordinates[node] = (
            scale * (coord[0] + border),
            scale * (coord[1] + border),
        )
    return (
        border,
        frames_per_cycle,
        layer_delta,
        new_coordinates,
        node_at,
        packet_trail,
        scale,
    )


@app.cell
def _():
    mo.image(src="scratch/tiled_loop_dir/frame0000.png")
    return


@app.cell
def _(
    border,
    ffmpeg_prefix,
    frames_per_cycle,
    g,
    layer_delta,
    new_coordinates,
    node_at,
    np,
    packet_trail,
    prot,
    results_directory,
    scale,
):
    def animation_cycles_from_file(file):
        file = os.path.join(results_directory, file)
        with open(file) as f:
            cycles = [[]]
            for line in f:
                if line[0] == "#":
                    continue
                if "!" in line:
                    cycles.append([])
                    continue
                cycles[-1].append(list(map(int, line.split())))
        cycles = cycles[:-1]
        return cycles


    def interpolate(x, y, t):
        return x * (1 - t) + y * t


    def animation_frames_from_cycles(cycles):

        frames = []

        cur_pos = {}

        first_cycle = cycles[0]
        for pid, psource, pdestination, layer, node in first_cycle:
            cur_pos[pid] = node

        def get_edge(prev, cur, layer, cycle_frame):
            px, py = new_coordinates[prev]
            x, y = new_coordinates[cur]

            px += layer * layer_delta * scale
            py += layer * layer_delta * scale
            x += layer * layer_delta * scale
            y += layer * layer_delta * scale

            first_x = interpolate(px, x, (cycle_frame) / frames_per_cycle)
            second_x = interpolate(px, x, (cycle_frame + 1) / frames_per_cycle)
            first_y = interpolate(py, y, (cycle_frame) / frames_per_cycle)
            second_y = interpolate(py, y, (cycle_frame + 1) / frames_per_cycle)

            return [[first_x, first_y], [second_x, second_y]]

        for cycle in cycles[1:]:
            for cycle_frame in range(frames_per_cycle):
                frames.append([])
                for pid, source, destination, layer, node in cycle:
                    if pid in cur_pos:
                        prev = cur_pos[pid]
                        edge = get_edge(prev, node, layer, cycle_frame)
                        frames[-1].append(
                            (pid, source, destination, layer, node, edge)
                        )
            for pid, source, destination, layer, node in cycle:
                cur_pos[pid] = node

        return frames


    random_color_index = {}


    def random_color(index):
        global random_color_index
        if index in random_color_index:
            return random_color_index[index]
        random_color_index[index] = mcolor.hsv_to_rgb(
            (np.random.rand(), np.random.rand(), 0.6)
        )
        return random_color_index[index]


    def pillow_color(color):
        return tuple(int(c * 255) for c in mcolor.to_rgb(color))


    def draw_graph_pillow(draw, scale, border):

        colors = [utils.type_color[g.node_type[x]] for x in range(g.n)]

        layers = [0]
        if prot == "CHIProtocol":
            layers += [-1, 1]

        for edge in g.g.edges():
            u, v = edge
            ux, uy = new_coordinates[u]
            vx, vy = new_coordinates[v]

            for layer in layers:
                ld = layer * layer_delta * scale
                draw.line(
                    [(ux + ld, uy + ld), (vx + ld, vy + ld)],
                    fill=pillow_color("lightgrey"),
                )

        for node in g.g.nodes():
            x, y = new_coordinates[node]
            draw.circle((x, y), radius=0.5 * scale, fill=colors[node])


    def default_background_drawing(draw, frames, frame_i):
        for frame in frames[max(0, frame_i - packet_trail + 1) : frame_i + 1]:
            for pid, source, destination, layer, node, edge in frame:
                draw.line(
                    edge, fill=pillow_color("lightgrey"), width=round(0.2 * scale)
                )


    def bum(draw, frames, frame_i):
        for frame in frames[max(0, frame_i - packet_trail + 1) : frame_i + 1]:
            for pid, x, y, nx, ny in frame:
                # print(x, y)
                x, y = new_coordinates[node_at[y][-x]]
                nx, ny = new_coordinates[node_at[ny][-nx]]
                draw.line(
                    [[x, y], [nx, ny]],
                    fill=pillow_color("gray"),
                    width=round(0.2 * scale),
                )


    def draw_animation(
        file, draw_function=default_background_drawing, max_cycles=None
    ):

        cycles = animation_cycles_from_file(file)
        if max_cycles != None:
            cycles = cycles[:max_cycles]

        frames = animation_frames_from_cycles(cycles)

        animation_dir = os.path.join(results_directory, file + "_dir")
        output_file = os.path.join(results_directory, file + ".mp4")

        os.makedirs(animation_dir, exist_ok=True)
        for file in os.listdir(animation_dir):
            os.remove(os.path.join(animation_dir, file))

        for frame_i in mo.status.progress_bar(range(len(frames))):
            # img = Image.new('RGB', (round(scale * (g.max_x + 2 * border)), round(scale * (g.max_y + 2 * border))), "white")
            img = Image.new(
                "RGB",
                (
                    round(scale * (g.max_x + 2 * border)),
                    round(scale * (g.max_y + 2 * border)),
                ),
                "white",
            )
            draw = ImageDraw.Draw(img)

            draw_graph_pillow(draw, scale, border)

            draw_function(draw, frames, frame_i)

            frame_file = os.path.join(animation_dir, f"frame{frame_i:04}.png")
            img.save(frame_file)

        subprocess.run(
            ffmpeg_prefix.split()
            + [os.path.join(animation_dir, "frame%4d.png"), output_file]
        )

        return mo.video(src=output_file, controls=True, autoplay=True, loop=False)


    def draw_from_source(source):
        def draw(draw, frames, frame_i):
            default_background_drawing(draw, frames, frame_i)

            sx, sy = new_coordinates[source]
            draw.circle(
                (sx, sy),
                radius=0.6 * scale,
                outline="red",
                width=round(0.4 * scale),
            )

            for frame in frames[max(0, frame_i - packet_trail + 1) : frame_i + 1]:
                for pid, psource, destination, layer, node, edge in frame:
                    if destination == source:
                        destination, psource = psource, destination
                    if psource != source:
                        continue
                    draw.line(
                        edge,
                        fill=pillow_color(random_color(destination)),
                        width=round(0.25 * scale),
                    )

                    dx, dy = new_coordinates[destination]
                    draw.circle(
                        (dx, dy),
                        radius=0.5 * scale,
                        outline=pillow_color(random_color(destination)),
                        width=round(0.3 * scale),
                    )

        return draw

    def hash_edge(edge):
        u, v = edge
        u = 100000 * u[0] + u[1]
        v = 100000 * v[0] + v[1]
        if u > v:
            u, v = v, u
        return u * 99999 + v

    def draw_heat(g):
        def helper(draw, frames, frame_i):
            m = {}
            for pid, psource, pdestination, layer, node, edge in frames[frame_i]:
                h = hash_edge(edge)
                if h not in m:
                    m[h] = 0
                m[h] += 1

            for pid, psource, pdestination, layer, node, edge in frames[frame_i]:
                h = hash_edge(edge)
                colors = [None, "green", "orange", "orange", "red"]
                draw.line(
                    edge,
                    fill=colors[m[h]],
                    width=round(0.5 * scale),
                )
            return draw

        return helper


    def follow_random_packet(g, counter = None):
        global \
            chosen_pid, \
            chosen_pid_source, \
            chosen_pid_source_neighbor, \
            chosen_pid_destination, \
            chosen_pids
        chosen_pid = None
        chosen_pid_source = None
        chosen_pid_source_neighbor = None
        chosen_pid_destination = None
        chosen_pids = None
        random.seed(42)

        def follow_random_packet_helper(draw, frames, frame_i):
            global \
                chosen_pid, \
                chosen_pid_source, \
                chosen_pid_source_neighbor, \
                chosen_pid_destination, \
                chosen_pids


            default_background_drawing(draw, frames, frame_i)

            if counter != None:
                if chosen_pids == None:
                    chosen_pids = [x[0] for x in random.sample(frames[frame_i], counter)]
            else:
                if chosen_pid == None:
                    pid, psource, pdestination, layer, node, edge = random.choice(
                        frames[frame_i]
                    )
                    chosen_pid = pid
                    chosen_pid_source = (
                        psource if g.node_type[psource] == "Core" else pdestination
                    )
                    chosen_pid_destination = (
                        pdestination if g.node_type[psource] == "Core" else psource
                    )

                sx, sy = new_coordinates[chosen_pid_source]
                draw.circle(
                    (sx, sy),
                    radius=0.6 * scale,
                    outline="red",
                    width=round(0.5 * scale),
                )
                dx, dy = new_coordinates[chosen_pid_destination]
                draw.circle(
                    (dx, dy),
                    radius=0.6 * scale,
                    outline="blue",
                    width=round(0.5 * scale),
                )

            # print(chosen_pid)
            for frame in frames[max(0, frame_i - packet_trail + 1) : frame_i + 1]:
                for pid, psource, pdestination, layer, node, edge in frame:
                    # print(pid, end=" ")
                    if counter == None and pid != chosen_pid:
                        continue
                    if counter != None and pid not in chosen_pids:
                        continue

                    layer_color = ["green", "orange", "red"]
                    color = layer_color[layer]

                    draw.line(edge, fill=color, width=round(0.5 * scale))

                    if counter == None and node == chosen_pid_source:
                        chosen_pid = None
            # print()

            return draw

        return follow_random_packet_helper


    # print(f"animation_{basename}")
    # draw_animation(f"animation_{basename}")

    # draw_animation("../../../WSE-CongCong/bumovie", draw_function=bum)
    return draw_animation, follow_random_packet


if __name__ == "__main__":
    app.run()
