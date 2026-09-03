import marimo

__generated_with = "0.21.1"
app = marimo.App(width="full")

with app.setup:
    import visualization_utils as utils

    import os
    import marimo as mo

    figs_in_rows = 2


    def show_hook(hook, pltcfg=None):
        hook_list = [hook[x]["fig"] for x in hook]

        if pltcfg != None:
            for value in hook:
                hook[value]["fig"].savefig(
                    f"scratch/{pltcfg['title']}_{value}.pdf"
                )

        return mo.vstack(
            [
                mo.hstack(hook_list[i : i + figs_in_rows])
                for i in range(0, len(hook_list), figs_in_rows)
            ]
        )


@app.cell
def _():
    results_directory = "output/results-1019"

    prots, gs, algos, arbs, trimmed_gens, rates, repeats = (
        utils.get_noc_parameters(results_directory)
    )
    gens = [f"{x}_Rate{y:.2f}" for x in trimmed_gens for y in rates]

    dropdown_list = [
        prot_down := mo.ui.dropdown(prots, label="Protocol", value=prots[0]),
        g_down := mo.ui.dropdown(gs, label="Topology", value=gs[0]),
        algo_down := mo.ui.dropdown(algos, label="Algorithm", value=algos[0]),
        arb_down := mo.ui.dropdown(arbs, label="Arbiter", value=arbs[0]),
        gen_down := mo.ui.dropdown(gens, label="Generator", value=gens[0]),
        repeat_down := mo.ui.dropdown(repeats, label="Repeat", value=repeats[0]),
    ]
    mo.vstack(dropdown_list)
    return (
        algo_down,
        arb_down,
        g_down,
        gen_down,
        prot_down,
        repeat_down,
        results_directory,
    )


@app.cell
def _(
    algo_down,
    arb_down,
    g_down,
    gen_down,
    prot_down,
    repeat_down,
    results_directory,
):
    global_basefile = f"{os.path.join(results_directory, f'heatmap_{prot_down.selected_key}_{g_down.selected_key}_{algo_down.selected_key}_{arb_down.selected_key}_{gen_down.selected_key}_Repeat{repeat_down.selected_key}')}"
    print(f"'{global_basefile}'")
    return (global_basefile,)


@app.cell
def _(global_basefile):
    def run_current():
        pltcfg = utils.cfg()
        hook = utils.draw_noc_heatmap(global_basefile, utils.parse_graph('data/Mesh4x4'))
        return show_hook(hook)
    run_current() 
    return


@app.cell
def _():
    def sum_queue_deflections():

        pltcfg = utils.cfg()

        pltcfg['title'] = "Mesh Propagation Results 8x8 0.63"
        hook = utils.draw_noc_heatmap('output/results-1012/heatmap_ReqRepProtocol20101_WithUTurnRouters_DijkstraRoutingPropagateDeflectionValues2_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.80_Repeat0'
            , utils.parse_graph('data/WithUTurnRouters'))
        return hook["edgeUsage0"]["fig"]
    sum_queue_deflections()
    return


@app.cell
def _():
    def multiple_layers_heatmap():

        def locg(file):
            g = utils.parse_graph(file)
            return g

        pltcfg = utils.cfg()

        pltcfg['title'] = "Mesh Propagation Results 8x8 0.63"
        hook = utils.draw_noc_heatmap(
            'output/results-991/heatmap_ReqRepProtocol20101_Mesh12x12_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.10_Repeat0'


    , locg('data/Mesh12x12'))
        return show_hook(hook)
    multiple_layers_heatmap()
    return


@app.cell
def _():
    def mesh_propagation_results():

        def locg(file):
            return utils.parse_graph(file)

        pltcfg = utils.cfg()

        pltcfg['title'] = "Mesh Propagation Results 8x8 0.63"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol10000_Mesh8x8_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.63_Repeat0', locg('data/Mesh8x8'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 8x8 0.63 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol10000_Mesh8x8_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.63_Repeat0', locg('data/Mesh8x8'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 8x8 0.64 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol10000_Mesh8x8_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.64_Repeat0', locg('data/Mesh8x8'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 8x8 0.64"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol10000_Mesh8x8_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.64_Repeat0', locg('data/Mesh8x8'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 12x12 0.72"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh12x12_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.72_Repeat0', locg('data/Mesh12x12'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 12x12 0.72 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh12x12_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.72_Repeat0', locg('data/Mesh12x12'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 12x12 0.77 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh12x12_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.77_Repeat0', locg('data/Mesh12x12'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 12x12 0.77 2-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh12x12_DijkstraRoutingPropagateQueueSize2_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.77_Repeat0', locg('data/Mesh12x12'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 12x12 0.73"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh12x12_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.73_Repeat0', locg('data/Mesh12x12'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 16x16 0.55"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh16x16_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.55_Repeat0', locg('data/Mesh16x16'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 16x16 0.55 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh16x16_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.55_Repeat0', locg('data/Mesh16x16'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 16x16 0.60 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh16x16_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.60_Repeat0', locg('data/Mesh16x16'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 16x16 0.60 2-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh16x16_DijkstraRoutingPropagateQueueSize2_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.60_Repeat0', locg('data/Mesh16x16'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results 16x16 0.56"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_Mesh16x16_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.56_Repeat0', locg('data/Mesh16x16'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results Reticle 0.78"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_WithUTurnRouters_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.78_Repeat0', locg('data/WithUTurnRouters'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results Reticle 0.78 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_WithUTurnRouters_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.78_Repeat0', locg('data/WithUTurnRouters'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results Reticle 0.90 1-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_WithUTurnRouters_DijkstraRoutingPropagateQueueSize1_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.90_Repeat0', locg('data/WithUTurnRouters'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results Reticle 0.90 2-hop"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_WithUTurnRouters_DijkstraRoutingPropagateQueueSize2_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.90_Repeat0', locg('data/WithUTurnRouters'))
        show_hook(hook, pltcfg)

        pltcfg['title'] = "Mesh Propagation Results Reticle 0.80"
        hook = utils.draw_noc_heatmap('output/results-991/heatmap_ReqRepProtocol20101_WithUTurnRouters_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.80_Repeat0', locg('data/WithUTurnRouters'))
        show_hook(hook, pltcfg)

        return show_hook(hook, pltcfg)

    mesh_propagation_results()
    return


@app.cell
def _():
    def test4x4():

        g = utils.parse_graph("data/Mesh4x4")
        g.max_x *= 2
        g.max_y *= 2
        g.coordinates = [(2 * x, 2 * y) for (x, y) in g.coordinates]

        hook = utils.draw_noc_heatmap(
            'output/results-954/heatmap_ReqRepProtocol10000_Mesh4x4_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.40_Repeat0'
    ,
            g,
        )

        return show_hook(hook)


    test4x4()
    return


@app.cell
def _():
    def test8x8():

        g = utils.parse_graph("data/Mesh8x8")
        g.max_x *= 2
        g.max_y *= 2
        g.coordinates = [(2 * x, 2 * y) for (x, y) in g.coordinates]

        hook = utils.draw_noc_heatmap(

    'output/results-940/heatmap_ReqRepProtocol10000_Mesh8x8_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsReadProbabilityGenerator-0.50_2000000Packets_Rate0.58_Repeat0'
    ,
            g,
        )

        return show_hook(hook)


    test8x8()
    return


@app.cell
def _():
    def mergingCsMCsIntoChannels():

        g = utils.parse_graph("data/WithUTurnRouters")
        g.max_x *= 2
        g.max_y *= 2
        g.coordinates = [(2 * x, 2 * y) for (x, y) in g.coordinates]

        hook = utils.draw_noc_heatmap(
            'output/results-833/heatmap_CHIProtocol_WithUTurnRouters_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsGenerator_10000Packets_Rate1.00_Repeat0'
    ,
            g,
        )

        return show_hook(hook)


    mergingCsMCsIntoChannels()
    return


@app.cell
def _():
    def rewriting_metrics():

        g = utils.parse_graph("data/WithUTurnRoutersLegacy")

        hook = utils.draw_noc_heatmap(
            "output/results-822/heatmap_CHIProtocol_WithUTurnRouters_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsGenerator_100000Packets_Rate0.80_Repeat0",
            g,
        )

        return show_hook(hook)


    rewriting_metrics()
    return


@app.cell
def _():
    def implementing_new_pipeline():

        g = utils.parse_graph("data/WithUTurnRouters")

        hook = utils.draw_noc_heatmap(
            "output/results-694/heatmap_CHIProtocol_WithUTurnRouters_DijkstraRouting_MinimumAverageArbiter_RateWithFixedPacketsGenerator_100000Packets_Rate0.80_Repeat0",
            g,
        )

        return show_hook(hook)


    implementing_new_pipeline()
    return


if __name__ == "__main__":
    app.run()
