import marimo

__generated_with = "0.21.1"
app = marimo.App(width="medium")

with app.setup:
    import marimo as mo
    import visualization_utils as utils

    figs_in_rows = 2


    def show_hook(hook, pltcfg=None):
        hook_list = [hook[x]["fig"] for x in hook]

        if pltcfg != None:
            for value in hook:
                hook[value]["fig"].savefig(
                    f"scratch/{pltcfg['title']}_{value}.pdf", bbox_inches="tight"
                )

        return mo.vstack(
            [
                mo.hstack(hook_list[i : i + figs_in_rows])
                for i in range(0, len(hook_list), figs_in_rows)
            ]
        )


@app.cell
def _():
    def implementing_threshold_propagation():
        pltcfg = utils.cfg()
        pltcfg["title"] = "MM_0.6_to_0.8"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency", "maxPacketLatency", "averageNetworkLatency", "maxNetworkLatency", "max_edgeUsage", "average_edgeUsage"]

        def pltfn(fig, ax):
            # ax.set_ylim(0, 80) # 12x12
            # ax.set_ylim(0, 100)
            # ax.set_ylim(0, 300)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.6, 0.8)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn
        pltcfg["pltfn"]["edgeUsage"] = pltfn
        pltcfg["filter"] = ["Propagate"]

        pltcfg["display_dict"] = {
            "DijkstraRouting": "Baseline",
            "DijkstraRoutingUpdateWeights1": "1-Hop",
            "DijkstraRoutingUpdateWeights2": "2-Hop",
            "DijkstraRoutingPropagateQueueSize1": "1-Hop",
            "DijkstraRoutingPropagateQueueSize2": "2-Hop",
            "DijkstraRoutingPropagateDeflectionValues1": "1-Hop Deflections",
            "DijkstraRoutingPropagateDeflectionValues2": "2-Hop Deflections",
            "edgeUsage" : "Link Load",
        }

        # hook = utils.init_noc_hook("output/results-956", values, pltcfg)
        # utils.add_noc_dir_to_hook("output/results-956", pltcfg, hook)
        # hook["edgeUsage"] = utils.init_noc_hookframe("output/results-956", "edgeUsage", pltcfg)

        hook = utils.init_noc_hook("output/results-1013", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-1013", pltcfg, hook)
        hook["edgeUsage"] = utils.init_noc_hookframe("output/results-1013", "edgeUsage", pltcfg)

        utils.merge_into_hookframe(hook["edgeUsage"], hook["average_edgeUsage"], pltcfg, "Average", style = {"linestyle" : "--"})
        utils.merge_into_hookframe(hook["edgeUsage"], hook["max_edgeUsage"], pltcfg, "Max", )

        new_hook = {}
        new_hook["edgeUsage"] = hook["edgeUsage"]
        return show_hook(new_hook, pltcfg)

    implementing_threshold_propagation()
    return


@app.cell
def _():
    def adding_deflections():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Adding Deflections"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency", "averageNetworkLatency", "maxNetworkLatency", "averageDeflections", "maxDeflections", "max_edgeUsage", "average_edgeUsage"]

        def pltfn(fig, ax):
            ax.set_ylim(0, 80) # 12x12
            ax.set_ylim(0, 100)
            ax.set_xticks([x / 100 for x in range(0, 100, 4)])
            ax.set_xlim(0.5, 0.65)
            ax.set_xlim(0.68, 0.82) # 12x12
            ax.set_xlim(0.68, 1)
            return

        def newpltfn(fig, ax):
            ax.set_ylim(36, 39)
            ax.set_xlim(0.5, 0.7)

        def newnewpltfn(fig, ax):
            ax.set_ylim(0, 2.5)
            ax.set_xlim(0.5, 0.7)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn
        pltcfg["pltfn"]["averageNetworkLatency"] = newpltfn
        pltcfg["pltfn"]["averageDeflections"] = newnewpltfn


        pltcfg["display_dict"] = {
            "DijkstraRouting": "Baseline",
            "DijkstraRoutingUpdateWeights1": "1-Hop Queue",
            "DijkstraRoutingUpdateWeights2": "2-Hop Queue",
            "DijkstraRoutingPropagateQueueSize1": "1-Hop Queue",
            "DijkstraRoutingPropagateQueueSize2": "2-Hop Queue",
            "DijkstraRoutingPropagateDeflectionValues1": "1-Hop Deflections",
            "DijkstraRoutingPropagateDeflectionValues2": "2-Hop Deflections",
        }

        hook = utils.init_noc_hook("output/results-992", values, pltcfg)
        # utils.add_noc_dir_to_hook("output/results-962", pltcfg, hook)
        # utils.add_noc_dir_to_hook("output/results-964", pltcfg, hook, "New, Just Baseline")
        # utils.add_noc_dir_to_hook("output/results-966", pltcfg, hook, "New, Queue Propagation")
        # utils.add_noc_dir_to_hook("output/results-995", pltcfg, hook) # Reticle
        # utils.add_noc_dir_to_hook("output/results-992", pltcfg, hook) # 12x12
        # utils.add_noc_dir_to_hook("output/results-996", pltcfg, hook) # Reticle, Hard
        # utils.add_noc_dir_to_hook("output/results-1012", pltcfg, hook) # Reticle, Hard

        return show_hook(hook)

    adding_deflections()
    return


@app.cell
def _():
    def mesh_prop_results():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Mesh Propagation Results"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_xticks([x / 100 for x in range(0, 100, 4)])
            # ax.set_ylim(10, 50) # 8x8
            # ax.set_xlim(0.58, 0.68) # 8x8
            # ax.set_ylim(10, 50) # 12x12
            # ax.set_xlim(0.65, 0.85) # 12x12
            # ax.set_ylim(20, 50) # 16x16
            # ax.set_xlim(0.5, 0.65) # 16x16
            ax.set_ylim(10, 100) # Reticle
            ax.set_xlim(0.7, 1) # Reticle
            return

        def custom(d):
            def pltfn(fig, ax):
                ax.set_xticks([x / 100 for x in range(0, 101, d["step"])])
                ax.set_ylim(d["ymin"], d["ymax"]) 
                ax.set_xlim(d["xmin"], d["xmax"])
            return pltfn

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        pltcfg["display_dict"] = {
            "DijkstraRouting": "Baseline",
            "DijkstraRoutingUpdateWeights1": "1-Hop",
            "DijkstraRoutingUpdateWeights2": "2-Hop",
            "DijkstraRoutingPropagateQueueSize1": "1-Hop",
            "DijkstraRoutingPropagateQueueSize2": "2-Hop",
        }

        pltcfg["pltfn"]["averagePacketLatency"] = custom({
            "ymin" : 15,
            "ymax" : 80,
            "xmin" : 0.4,
            "xmax" : 0.8,
            "step" : 4,
        })

        hooks = {}

        pltcfg["title"] = "Mesh Propagation Results Reticle"
        # pltcfg["pltfn"]["averagePacketLatency"] = custom({
        #     "ymin" : 10,
        #     "ymax" : 100,
        #     "xmin" : 0.7,
        #     "xmax" : 1,
        #     "step" : 4,
        # })
        # pltcfg["style"]["averagePacketLatency"] = {
        #     "color" : "C0",
        # }
        hook = utils.init_noc_hook("output/results-956", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-959", pltcfg, hook)  # Reticle
        show_hook(hook, pltcfg)
        hooks["Reticle"] = hook

        pltcfg["title"] = "Mesh Propagation Results 12x12"
        # pltcfg["pltfn"]["averagePacketLatency"] = custom({
        #     "ymin" : 15,
        #     "ymax" : 50,
        #     "xmin" : 0.65,
        #     "xmax" : 0.85,
        #     "step" : 2,
        # })
        # pltcfg["style"]["averagePacketLatency"] = {
        #     "color" : "C1",
        # }
        hook = utils.init_noc_hook("output/results-956", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-960", pltcfg, hook) # 12x12
        show_hook(hook, pltcfg)
        hooks["12x12"] = hook

        pltcfg["title"] = "Mesh Propagation Results 16x16"
        # pltcfg["pltfn"]["averagePacketLatency"] = custom({
        #     "ymin" : 20,
        #     "ymax" : 50,
        #     "xmin" : 0.5,
        #     "xmax" : 0.65,
        #     "step" : 2,
        # })
        # pltcfg["style"]["averagePacketLatency"] = {
        #     "color" : "C2",
        # }
        hook = utils.init_noc_hook("output/results-956", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-958", pltcfg, hook)  # 16x16
        show_hook(hook, pltcfg)
        hooks["16x16"] = hook

        pltcfg["title"] = "Mesh Propagation Results 20x20"
        hook = utils.init_noc_hook("output/results-956", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-1016", pltcfg, hook)  # 16x16
        show_hook(hook, pltcfg)
        hooks["20x20"] = hook

        new_hooks = []

        pltcfg["title"] = "Mesh Propagation Results 12x12"
        hook = {}
        hook["averagePacketLatency"] = utils.init_noc_hookframe("output/results-956", "averagePacketLatency", pltcfg)
        utils.merge_into_hookframe(hook["averagePacketLatency"], hooks["12x12"]["averagePacketLatency"], pltcfg)
        show_hook(hook, pltcfg)
        new_hooks.append(hook["averagePacketLatency"]["fig"])


        pltcfg["title"] = "Mesh Propagation Results 12x12 + 16x16"
        hook["averagePacketLatency"] = utils.init_noc_hookframe("output/results-956", "averagePacketLatency", pltcfg)
        utils.merge_into_hookframe(hook["averagePacketLatency"], hooks["12x12"]["averagePacketLatency"], pltcfg)
        pltcfg["use_labels"] = False
        utils.merge_into_hookframe(hook["averagePacketLatency"], hooks["16x16"]["averagePacketLatency"], pltcfg)
        show_hook(hook, pltcfg)
        new_hooks.append(hook["averagePacketLatency"]["fig"])

        pltcfg["title"] = "Mesh Propagation Results 12x12 + 16x16 + 20x20"
        pltcfg["use_labels"] = True
        hook["averagePacketLatency"] = utils.init_noc_hookframe("output/results-956", "averagePacketLatency", pltcfg)
        utils.merge_into_hookframe(hook["averagePacketLatency"], hooks["12x12"]["averagePacketLatency"], pltcfg)
        pltcfg["use_labels"] = False
        utils.merge_into_hookframe(hook["averagePacketLatency"], hooks["16x16"]["averagePacketLatency"], pltcfg)
        utils.merge_into_hookframe(hook["averagePacketLatency"], hooks["20x20"]["averagePacketLatency"], pltcfg)
        show_hook(hook, pltcfg)
        new_hooks.append(hook["averagePacketLatency"]["fig"])

        return mo.hstack(new_hooks)


        # pltcfg["title"] = "Mesh Propagation Results 8x8"
        # pltcfg["pltfn"]["averagePacketLatency"] = custom({
        #     "ymin" : 10,
        #     "ymax" : 50,
        #     "xmin" : 0.58,
        #     "xmax" : 0.68,
        #     "step" : 1,
        # })
        # hook = utils.init_noc_hook("output/results-956", values, pltcfg)
        # utils.add_noc_dir_to_hook("output/results-956", pltcfg, hook) # 8x8
        # show_hook(hook)
        # hooks.append(hook)

        return mo.vstack([x["averagePacketLatency"]["fig"] for x in hooks])

    mesh_prop_results()
    return


@app.cell
def _():
    def test4x4():
        pltcfg = utils.cfg()
        pltcfg["title"] = "4x4"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(0, 50)
            ax.set_xticks([x / 100 for x in range(0, 100, 10)])
            ax.set_xlim(0.35, 0.45)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        pltcfg["display_dict"] = {
            "DijkstraRouting": "Baseline",
            "DijkstraRoutingUpdateWeights1": "1-Hop",
            "DijkstraRoutingUpdateWeights2": "2-Hop",
        }

        hook = utils.init_noc_hook("output/results-945/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-945", pltcfg, hook, "Cs to MCs,")
        utils.add_noc_dir_to_hook(
            "output/results-954", pltcfg, hook, "All to All,"
        )
        # utils.add_noc_dir_to_hook("output/results-937", pltcfg, hook, "Mesh8x8")
        # utils.add_noc_dir_to_hook("output/results-930", pltcfg, hook, "Mesh12x12")
        # utils.add_noc_dir_to_hook("output/results-932", pltcfg, hook, "Mesh11x11")
        # utils.add_noc_dir_to_hook("output/results-933", pltcfg, hook, "Mesh10x10")
        # utils.add_noc_dir_to_hook("output/results-926", pltcfg, hook)
        return show_hook(hook, pltcfg)


    test4x4()
    return


@app.cell
def _():
    def test16x16():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Testing 16x16"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(10, 50)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.5, 0.7)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-942/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-942", pltcfg, hook)
        # utils.add_noc_dir_to_hook("output/results-937", pltcfg, hook, "Mesh8x8")
        # utils.add_noc_dir_to_hook("output/results-930", pltcfg, hook, "Mesh12x12")
        # utils.add_noc_dir_to_hook("output/results-932", pltcfg, hook, "Mesh11x11")
        # utils.add_noc_dir_to_hook("output/results-933", pltcfg, hook, "Mesh10x10")
        # utils.add_noc_dir_to_hook("output/results-926", pltcfg, hook)
        return show_hook(hook, pltcfg)


    test16x16()
    return


@app.cell
def _():
    def test8x8():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Testing 8x8"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(10, 50)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.5, 0.7)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-940/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-940", pltcfg, hook)
        # utils.add_noc_dir_to_hook("output/results-937", pltcfg, hook, "Mesh8x8")
        # utils.add_noc_dir_to_hook("output/results-930", pltcfg, hook, "Mesh12x12")
        # utils.add_noc_dir_to_hook("output/results-932", pltcfg, hook, "Mesh11x11")
        # utils.add_noc_dir_to_hook("output/results-933", pltcfg, hook, "Mesh10x10")
        # utils.add_noc_dir_to_hook("output/results-926", pltcfg, hook)
        return show_hook(hook, pltcfg)


    test8x8()
    return


@app.cell
def _():
    def nomcinjectionprop():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Only Cores Propagate"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (16 / 2.54, 8 / 2.54)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(10, 50)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.5, 0.7)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-937/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-938", pltcfg, hook)
        return show_hook(hook, pltcfg)


    nomcinjectionprop()
    return


@app.cell
def _():
    def reqrep_readwrite_ctrldat_in_mesh():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Protocols in Mesh"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            # ax.set_ylim(10, 50)
            ax.set_xticks([x / 100 for x in range(0, 101, 4)])
            ax.set_xlim(0.5, 1)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-931/", values, pltcfg)
        # utils.add_noc_dir_to_hook("output/results-930", pltcfg, hook, "Mesh12x12")
        # utils.add_noc_dir_to_hook("output/results-932", pltcfg, hook, "Mesh11x11")
        # utils.add_noc_dir_to_hook("output/results-933", pltcfg, hook, "Mesh10x10")
        utils.add_noc_dir_to_hook("output/results-933", pltcfg, hook)
        return show_hook(hook)


    reqrep_readwrite_ctrldat_in_mesh()
    return


@app.cell
def _():
    def check_mesh_propagation_same_layer():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Mesh Propagation, Same Layer"
        pltcfg["horizontal_plot_proportion"] = 0.8
        # pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(10, 50)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.5, 0.8)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-926/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-926", pltcfg, hook)
        return show_hook(hook)


    check_mesh_propagation_same_layer()
    return


@app.cell
def _():
    def implementing_multiple_layers():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Implementing multiple layers"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            # ax.set_ylim(10, 100)
            # ax.set_xticks([x / 100 for x in range(0, 100, 4)])
            # ax.set_xlim(0.5, 1)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-918/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-918", pltcfg, hook)
        return show_hook(hook)


    implementing_multiple_layers()
    return


@app.cell
def _():
    def propagation_in_mesh():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Propagation in Mesh"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(10, 100)
            ax.set_xticks([x / 100 for x in range(0, 100, 4)])
            ax.set_xlim(0.5, 1)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        # hook = utils.init_noc_hook("output/results-640", values, pltcfg)
        # utils.add_noc_dir_to_hook("output/results-640", pltcfg, hook, "Previous")
        # utils.add_noc_dir_to_hook("output/results-876", pltcfg, hook, "Channel agnostic insertion")
        # utils.add_noc_dir_to_hook("output/results-877", pltcfg, hook, "Mesh10x10")
        # utils.add_noc_dir_to_hook("output/results-879", pltcfg, hook, "Mesh20x20")
        # utils.add_noc_dir_to_hook("output/results-880", pltcfg, hook, "Mesh8x8")
        # utils.add_noc_dir_to_hook("output/results-881", pltcfg, hook, "Mesh9x9")
        hook = utils.init_noc_hook("output/results-924/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-924", pltcfg, hook)
        return show_hook(hook)


    propagation_in_mesh()
    return


@app.cell
def _():
    def implementing_mesh():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Implementing Mesh"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(10, 40)
            ax.set_xticks([x / 100 for x in range(0, 100, 4)])
            ax.set_xlim(0.5, 1)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        # hook = utils.init_noc_hook("output/results-640", values, pltcfg)
        # utils.add_noc_dir_to_hook("output/results-640", pltcfg, hook, "Previous")
        # utils.add_noc_dir_to_hook("output/results-876", pltcfg, hook, "Channel agnostic insertion")
        # utils.add_noc_dir_to_hook("output/results-877", pltcfg, hook, "Mesh10x10")
        # utils.add_noc_dir_to_hook("output/results-879", pltcfg, hook, "Mesh20x20")
        # utils.add_noc_dir_to_hook("output/results-880", pltcfg, hook, "Mesh8x8")
        # utils.add_noc_dir_to_hook("output/results-881", pltcfg, hook, "Mesh9x9")
        hook = utils.init_noc_hook("output/results-920/", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-920", pltcfg, hook)
        return show_hook(hook)


    implementing_mesh()
    return


@app.cell
def _():
    def merging_cs_mcs_into_channels_3x2():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Merging Cs-MCs into channels, 3x2"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(70, 120)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.2, 0.5)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-767", values, pltcfg)
        utils.add_noc_dir_to_hook("output/results-767", pltcfg, hook, "Old")
        # utils.add_noc_dir_to_hook( "output/results-842", pltcfg, hook, "All UTurns, lol" )
        utils.add_noc_dir_to_hook(
            "output/results-864", pltcfg, hook, "UTurns fixed"
        )
        return show_hook(hook)


    merging_cs_mcs_into_channels_3x2()
    return


@app.cell
def _():
    def merging_cs_mcs_into_channels():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Merging Cs-MCs into channels"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(25, 100)
            ax.set_xticks([x / 100 for x in range(0, 100, 2)])
            ax.set_xlim(0.6, 0.9)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-639", values, pltcfg)
        utils.add_noc_dir_to_hook(
            "output/results-639", pltcfg, hook, "Previous bad"
        )
        utils.add_noc_dir_to_hook("output/results-640", pltcfg, hook, "Previous")
        utils.add_noc_dir_to_hook("output/results-837", pltcfg, hook, "First Run")

        return show_hook(hook)


    merging_cs_mcs_into_channels()
    return


@app.cell
def _():
    def rewriting_metric_collection():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Rewriting Metrics Collection"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            # ax.set_ylim(70, 120)
            # ax.set_xticks([x / 100 for x in range(0, 100, 5)])
            # ax.set_xlim(0, 0.5)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-771", values, pltcfg)
        utils.add_noc_dir_to_hook(
            "output/results-771",
            pltcfg,
            hook,
            "Moved packet statistics to end of step",
        )
        utils.add_noc_dir_to_hook(
            "output/results-772",
            pltcfg,
            hook,
            "All statistics outside",
        )
        utils.add_noc_dir_to_hook(
            "output/results-803",
            pltcfg,
            hook,
            "Remove all export functions",
        )

        return show_hook(hook)


    rewriting_metric_collection()
    return


@app.cell
def _():
    def fixing_propagation_bug():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Fixing propagation bug"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(70, 120)
            ax.set_xticks([x / 100 for x in range(0, 100, 5)])
            ax.set_xlim(0, 0.5)
            return

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-767", values, pltcfg)
        utils.add_noc_dir_to_hook(
            "output/results-753",
            pltcfg,
            hook,
            "Hard",
        )
        utils.add_noc_dir_to_hook(
            "output/results-767",
            pltcfg,
            hook,
            "Soft",
        )

        return show_hook(hook)


    fixing_propagation_bug()
    return


@app.cell
def _():
    def testing_propagation_in_2x3():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Testing propagation in 2x3 topology"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(70, 120)
            ax.set_xticks([x / 100 for x in range(0, 100, 5)])
            ax.set_xlim(0, 0.5)

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-751", values, pltcfg)
        # utils.add_noc_dir_to_hook(
        #     "output/results-751",
        #     pltcfg,
        #     hook,
        #     "Bugged"
        # )
        utils.add_noc_dir_to_hook(
            "output/results-753",
            pltcfg,
            hook,
        )

        return show_hook(hook)


    testing_propagation_in_2x3()
    return


@app.cell
def _():
    def implementing_tiling_topologies():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Implementing Tiling Topologies"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            # ax.set_ylim(25, 100)
            ax.set_xticks([x / 100 for x in range(0, 100, 5)])
            # ax.set_xlim(0.7, 1)

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-736", values, pltcfg)
        utils.add_noc_dir_to_hook(
            "output/results-736",
            pltcfg,
            hook,
            "Testing tiling",
        )

        return show_hook(hook)


    implementing_tiling_topologies()
    return


@app.cell
def _():
    def penalization_at_distance():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Penalization at Distance"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(25, 100)
            ax.set_xticks([x / 100 for x in range(50, 100, 2)])
            ax.set_xlim(0.7, 1)

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-699", values, pltcfg)
        utils.add_noc_dir_to_hook(
            "output/results-699",
            pltcfg,
            hook,
            "Original",
        )
        utils.add_noc_dir_to_hook(
            "output/results-711",
            pltcfg,
            hook,
            "Propagation dist. 1",
        )
        utils.add_noc_dir_to_hook(
            "output/results-707",
            pltcfg,
            hook,
            "Propagation dist. 2",
        )
        utils.add_noc_dir_to_hook(
            "output/results-706",
            pltcfg,
            hook,
            "Propagation dist. 3",
        )
        utils.add_noc_dir_to_hook(
            "output/results-710",
            pltcfg,
            hook,
            "Propagation dist. 4",
        )
        return show_hook(hook, pltcfg)


    penalization_at_distance()
    return


@app.cell
def _():
    def penalizing_injection_edges():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Penalizing Injection Edges"
        pltcfg["horizontal_plot_proportion"] = 0.8
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(25, 100)
            ax.set_xticks([x / 100 for x in range(50, 100, 2)])
            ax.set_xlim(0.7, 1)

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-691", values, pltcfg)
        utils.add_noc_dir_to_hook(
            "output/results-691",
            pltcfg,
            hook,
        )
        return show_hook(hook, pltcfg)


    penalizing_injection_edges()
    return


@app.cell
def _():
    def penalizing_injection_edges_implementation():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Penalizing Injection Edges Implementation"

        values = ["averagePacketLatency"]

        hook = utils.init_noc_hook("output/results-666", values, pltcfg)

        utils.add_noc_dir_to_hook(
            "output/results-666", pltcfg, hook, "Class with unique_ptr owners"
        )

        utils.add_noc_dir_to_hook(
            "output/results-670", pltcfg, hook, "Added updateWeights function"
        )

        utils.add_noc_dir_to_hook(
            "output/results-674",
            pltcfg,
            hook,
            "Created DijkstraRoutingUpdateWeights class,\nweights aren't changed",
        )

        utils.add_noc_dir_to_hook(
            "output/results-675",
            pltcfg,
            hook,
            "Weight is one if injection is not empty",
        )

        utils.add_noc_dir_to_hook(
            "output/results-686", pltcfg, hook, 'Queue "size" bug fixed, min=2'
        )

        utils.add_noc_dir_to_hook(
            "output/results-687", pltcfg, hook, "Weight=stack"
        )

        return show_hook(hook)


    penalizing_injection_edges_implementation()
    return


@app.cell
def _():
    def fixing_min_values():

        pltcfg = utils.cfg()
        pltcfg["title"] = "Fixing Min Values"

        values = ["minPacketLatency", "minNetworkLatency", "minInjectionDelay"]

        hook = utils.init_noc_hook("output/results-656", values, pltcfg)

        utils.add_noc_dir_to_hook("output/results-656", pltcfg, hook, "Baseline")

        utils.add_noc_dir_to_hook("output/results-657", pltcfg, hook, "New")

        return show_hook(hook, pltcfg)


    fixing_min_values()
    return


@app.cell
def _():
    def changing_headers():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Changing Headers"

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(25, 60)

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        return show_hook(utils.plot_noc_dir("output/results-656", values, pltcfg))


    changing_headers()
    return


@app.cell
def _():
    def optimizing_straight_arbiter():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Optimizing Straight Arbiter"
        pltcfg["horizontal_plot_proportion"] = 0.6
        pltcfg["figs_resolution"] = (10, 5)

        def pltfn(fig, ax):
            ax.set_xlim(0.5, 0.85)
            ax.set_ylim(25, 60)
            ax.set_xticks([x / 100 for x in range(50, 85, 5)])

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        values = ["averagePacketLatency"]

        hook = utils.init_noc_hook("output/results-609", values, pltcfg)

        utils.add_noc_dir_to_hook("output/results-609", pltcfg, hook, "Baseline")

        utils.add_noc_dir_to_hook(
            "output/results-639", pltcfg, hook, "Optimized, no sorting"
        )

        utils.add_noc_dir_to_hook(
            "output/results-640", pltcfg, hook, "Optimized, sorted"
        )

        return show_hook(hook, pltcfg)


    optimizing_straight_arbiter()
    return


@app.cell
def _():
    def fixing_bum_noc_discrepancy():
        pltcfg = utils.cfg()
        pltcfg["title"] = "Fixing BUM-noc discrepancy"
        pltcfg["horizontal_plot_proportion"] = 0.6
        pltcfg["figs_resolution"] = (10, 5)

        values = ["averagePacketLatency"]

        def pltfn(fig, ax):
            ax.set_ylim(30, 50)
            ax.set_xlim(0.5, 0.85)

        pltcfg["pltfn"]["averagePacketLatency"] = pltfn

        hook = utils.init_noc_hook("output/results-496", values, pltcfg)

        utils.add_noc_dir_to_hook(
            "output/results-496", pltcfg, hook, label_prefix="Baseline"
        )

        utils.add_bum_dir_to_hook(
            "../WSE-CongCong/sweep_results_good/", pltcfg, hook, "BUM"
        )

        #### utils.add_noc_dir_to_hook( "output/results-531", pltcfg, hook, label_prefix="Unsorted" )

        #### utils.add_noc_dir_to_hook( "output/results-543", pltcfg, hook, label_prefix="Sorted" )

        #### utils.add_noc_dir_to_hook( "output/results-546", pltcfg, hook, label_prefix="Sorted but breaks ties" )

        #### utils.add_noc_dir_to_hook( "output/results-551-SNEW", pltcfg, hook, label_prefix="Tie-breaker penalizes turning" )

        utils.add_noc_dir_to_hook(
            "output/results-557-ESWN",
            pltcfg,
            hook,
            label_prefix="ESWN Arbiter, tie-breaker penalizes turning",
        )

        utils.add_bum_dir_to_hook(
            "../WSE-CongCong/sweep_results/",
            pltcfg,
            hook,
            "BUM, without the tie breaker",
        )

        return show_hook(hook, pltcfg)


    fixing_bum_noc_discrepancy()
    return


@app.cell
def _():
    def compare_new_topology():
        pltcfg = utils.cfg()

        pltcfg["title"] = "Comparing new router restrictions"

        values = utils.all_values

        hook = utils.init_noc_hook("output/results-564", values, pltcfg)

        utils.add_noc_dir_to_hook(
            "output/results-564", pltcfg, hook, label_prefix="Previous Routers"
        )
        utils.add_noc_dir_to_hook(
            "output/results-600", pltcfg, hook, label_prefix="New Routers"
        )

        return show_hook(hook)


    compare_new_topology()
    return


@app.cell
def _():
    def f_564():
        pltcfg = utils.cfg()
        values = ["averagePacketLatency"]

        hook = utils.init_noc_hook("output/results-564", values, pltcfg)

        utils.add_noc_dir_to_hook(
            "output/results-564", pltcfg, hook, label_prefix="Baseline"
        )
        utils.add_noc_dir_to_hook(
            "output/results-584", pltcfg, hook, label_prefix="Direction Graph"
        )
        utils.add_noc_dir_to_hook(
            "output/results-585",
            pltcfg,
            hook,
            label_prefix="Not straight Direction Graph",
        )
        utils.add_noc_dir_to_hook(
            "output/results-589",
            pltcfg,
            hook,
            label_prefix="ValidMovement Routing",
        )

        return show_hook(hook)


    f_564()
    return


@app.cell
def _():
    def f_528_530():

        pltcfg = utils.cfg()
        values = ["averagePacketLatency"]

        hook = utils.init_noc_hook("output/results-528", values, pltcfg)

        utils.add_noc_dir_to_hook(
            "output/results-528", pltcfg, hook, label_prefix="Original ESWN"
        )

        utils.add_noc_dir_to_hook(
            "output/results-530", pltcfg, hook, label_prefix="New ESWN"
        )

        return show_hook(hook)


    f_528_530()
    return


@app.cell
def _():
    def tmp_tie_stats():
        file = "scratch/tie_stats"
        with open(file) as f:
            d = {}
            arbitrations_at_node = {}
            for line in f:
                node, tie_val, val = map(int, line.split())

                if node not in d:
                    d[node] = {}
                if tie_val not in d[node]:
                    d[node][tie_val] = {}
                if val not in d[node][tie_val]:
                    d[node][tie_val][val] = 0
                d[node][tie_val][val] += 1

                if node not in arbitrations_at_node:
                    arbitrations_at_node[node] = 0
                arbitrations_at_node[node] += 1

            for node in d:
                print(f"Node {node} ", end="")
                if node == 131:
                    print("(on the edge, connected to UTurn router)")
                elif node == 116:
                    print("(not the most central)")
                else:
                    print("(central node)")

                for tie_val in sorted(d[node]):
                    new_d = {}
                    for x in sorted(d[node][tie_val]):
                        new_d[x] = d[node][tie_val][x]
                    print(f"Tie value {tie_val} : {new_d}")


    tmp_tie_stats()
    return


if __name__ == "__main__":
    app.run()
