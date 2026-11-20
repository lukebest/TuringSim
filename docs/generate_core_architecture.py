#!/usr/bin/env python3
"""Generate a standalone, editable SVG of the core-level integration.

Run from any directory (Python standard library only):
    python generate_core_architecture.py --output core_architecture.svg

Solid connectors carry files. Shared files have a single named source and
connected branches to every consumer. No wrapper/control-flow layer is drawn.

Interfaces checked against wrapper/run.py, WG generate_nodes/generate_traces,
and integration/core_level. This script never imports or executes the pipeline.
"""
import argparse
from dataclasses import dataclass
from pathlib import Path
import xml.etree.ElementTree as ET


SVG = 'http://www.w3.org/2000/svg'
ET.register_namespace('', SVG)
WIDTH, HEIGHT = 2580, 940
COLORS = {
    'ink': '#172b43', 'muted': '#53657a', 'line': '#5b7088',
    'system': '#537bac', 'dag': '#4a8b7b',
    'wg': ('#edf4ff', '#537bac'),
    'integration': ('#eaf6f3', '#4a8b7b'),
    'sim': ('#fff2e4', '#bb8247'),
    'validation': ('#f1eef9', '#82719f'),
}


def element(parent, tag, **attrs):
    return ET.SubElement(parent, f'{{{SVG}}}{tag}', {
        key.rstrip('_').replace('_', '-'): str(value) for key, value in attrs.items()})


def text(parent, x, y, lines, *, size=22, color=None, weight=400, mono=False):
    node = element(parent, 'text', x=x, y=y, fill=color or COLORS['ink'],
                   font_size=size, font_weight=weight,
                   font_family='DejaVu Sans Mono, monospace' if mono else 'DejaVu Sans, Arial, sans-serif')
    for index, line in enumerate(lines):
        element(node, 'tspan', x=x, dy=0 if not index else size * 1.45).text = line
    return node


@dataclass(frozen=True)
class Box:
    key: str
    x: int
    y: int
    width: int
    height: int
    category: str
    title: str
    script: str
    description: tuple

    @property
    def right(self):
        return self.x + self.width


BOXES = (
    Box('stage1', 280, 260, 340, 210, 'wg', '1  WSE WG · Stage 1', 'generate_nodes.py',
        ('Model + parallelism', 'Node operations and', 'tensor dependencies')),
    Box('stage2', 850, 260, 340, 210, 'wg', '2  WSE WG · Stage 2', 'generate_traces.py',
        ('Tile and map operations', 'Per-core instructions', 'and synchronization')),
    Box('adapter', 1420, 260, 340, 210, 'integration', '3  Trace adapter', 'trace_schedule.py',
        ('Convert instructions', 'into a dependency DAG', 'Compute + packet ops')),
    Box('optimizer', 280, 650, 340, 210, 'integration', '4  Mapping optimizer', 'mapping_optimizer.py',
        ('Place whole node blocks', 'Arrange cores inside nodes', 'Minimize packet distance')),
    Box('mapper', 850, 650, 340, 210, 'integration', '5  Topology mapper', 'topology_mapper.py',
        ('Fixed wafer geometry', 'Apply selected placement', 'Preserve core/bank IDs')),
    Box('simulator', 1420, 650, 340, 210, 'sim', '6  NoC simulator', 'TraceProtocol + simulator',
        ('Execute the DAG', 'Route and deliver packets', 'Measure network behavior')),
    Box('validation', 1990, 650, 340, 210, 'validation', '7  Validation', 'wrapper/run.py',
        ('Check timing and counters', 'Verify dependency audit', 'Report PASS / FAIL')),
)


@dataclass(frozen=True)
class Connection:
    key: str
    points: tuple
    files: tuple
    label: tuple
    source: str = ''
    target: str = ''
    label_lines: tuple = ()
    branch_of: str = ''
    color: str = 'line'


CONNECTIONS = (
    Connection('system', ((24, 140), (200, 140), (200, 820), (280, 820)),
               ('system.json',), (28, 111), target='optimizer', color='system'),
    Connection('system-upper', ((200, 140), (1220, 140), (1220, 420), (1420, 420)),
               ('system.json',), (), target='adapter', branch_of='system', color='system'),
    Connection('system-mapper', ((650, 140), (650, 820), (850, 820)),
               ('system.json',), (), target='mapper', branch_of='system-upper', color='system'),
    Connection('system-stage1', ((200, 420), (280, 420)),
               ('system.json',), (), target='stage1', branch_of='system', color='system'),
    Connection('system-stage2', ((650, 420), (850, 420)),
               ('system.json',), (), target='stage2', branch_of='system-mapper', color='system'),
    Connection('model', ((24, 330), (280, 330)),
               ('configs/<model>.json',), (24, 285), target='stage1',
               label_lines=('configs/', '<model>.json')),
    Connection('node-csvs', ((620, 330), (850, 330)),
               ('nodes/decode/node_*/<iter>.csv', 'graph/node_*/<iter>.csv'),
               (670, 225), source='stage1', target='stage2',
               label_lines=('nodes/decode/', 'node_*/<iter>.csv', 'graph/node_*/', '<iter>.csv')),
    Connection('stage2-tiling', ((730, 450), (850, 450)),
               ('configs/tiling.json',), (670, 487), target='stage2',
               label_lines=('configs/', 'tiling.json')),
    Connection('core-traces', ((1190, 330), (1420, 330)),
               ('traces/decode/node_*/<iter>/core_*.csv',),
               (1240, 248), source='stage2', target='adapter',
               label_lines=('traces/decode/', 'node_*/<iter>/', 'core_*.csv')),
    Connection('dag-bus', ((1760, 330), (1810, 330), (1810, 550),
                           (220, 550), (220, 720), (280, 720)),
               ('adapter/*.dag',), (1540, 522), source='adapter', target='optimizer', color='dag'),
    Connection('dag-simulator', ((1280, 550), (1280, 690), (1420, 690)),
               ('adapter/*.dag',), (), target='simulator', branch_of='dag-bus', color='dag'),
    Connection('dag-validation', ((1810, 550), (1900, 550), (1900, 690), (1990, 690)),
               ('adapter/*.dag',), (), target='validation', branch_of='dag-bus', color='dag'),
    Connection('placement', ((620, 720), (850, 720)),
               ('map_opt/mapping.json',), (670, 680), source='optimizer', target='mapper',
               label_lines=('map_opt/', 'mapping.json')),
    Connection('topology', ((1190, 780), (1420, 780)),
               ('mapper/mapping.csv',), (1220, 752), source='mapper', target='simulator'),
    Connection('simulator-config', ((1240, 835), (1420, 835)),
               ('config.txt',), (1260, 808), target='simulator'),
    Connection('simulator-results', ((1760, 760), (1990, 760)),
               ('statistics_*', 'trace_timing_*', 'trace_validation_*'),
               (1770, 682), source='simulator', target='validation'),
    Connection('heatmap', ((1760, 835), (1800, 835), (1800, 900), (1940, 900)),
               ('heatmap_*',), (1830, 878), source='simulator'),
    Connection('summary', ((2330, 760), (2550, 760)),
               ('wrapper.log',), (2370, 728), source='validation'),
)

def draw_box(parent, box):
    group = element(parent, 'g', id=box.key, data_kind='component')
    fill, stroke = COLORS[box.category]
    element(group, 'rect', x=box.x, y=box.y, width=box.width,
            height=box.height, rx=14, fill=fill, stroke=stroke, stroke_width=2)
    text(group, box.x + 22, box.y + 43, (box.title,), size=25, weight=600)
    text(group, box.x + 22, box.y + 77, (box.script,), size=17, mono=True,
         color=COLORS['muted'])
    text(group, box.x + 22, box.y + 116, box.description, size=21)


def draw_connection(parent, connection):
    group = element(parent, 'g', id=connection.key, data_kind='file-flow',
                    data_source=connection.source, data_target=connection.target,
                    data_branch_of=connection.branch_of)
    element(group, 'title').text = ' + '.join(connection.files)
    element(group, 'polyline',
                   points=' '.join(f'{x},{y}' for x, y in connection.points),
                   fill='none', stroke=COLORS[connection.color], stroke_width=2.3,
                   stroke_linejoin='round', marker_end=f'url(#arrow-{connection.color})')
    if connection.label:
        text(group, *connection.label, connection.label_lines or connection.files,
             size=17, mono=True, color=COLORS[connection.color])


def build_svg(*, title='Core-level integration architecture', transparent=False):
    root = ET.Element(f'{{{SVG}}}svg', {
        'width': str(WIDTH), 'height': str(HEIGHT), 'viewBox': f'0 0 {WIDTH} {HEIGHT}',
        'role': 'img', 'aria-labelledby': 'diagram-title diagram-description'})
    element(root, 'title', id='diagram-title').text = title
    element(root, 'desc', id='diagram-description').text = (
        'Core-level WSE workload generation, trace-to-DAG adaptation, '
        'hierarchical mapping, topology generation, NoC simulation and validation. '
        'Inputs enter the left of component boxes and outputs leave the right. '
        'A single system.json source branches to both WG stages, the adapter, '
        'the optimizer and the mapper. The adapter DAG branches to the optimizer, '
        'simulator and validator. Junction dots identify shared-file branches.')
    defs = element(root, 'defs')
    for color in ('line', 'system', 'dag'):
        marker = element(defs, 'marker', id=f'arrow-{color}', viewBox='0 0 10 10', refX=9, refY=5,
                         markerWidth=9, markerHeight=9, orient='auto-start-reverse',
                         markerUnits='userSpaceOnUse')
        element(marker, 'path', d='M 0 0 L 10 5 L 0 10 Z', fill=COLORS[color])
    if not transparent:
        element(root, 'rect', width=WIDTH, height=HEIGHT, fill='#ffffff')
    text(root, 24, 62, (title,), size=40, weight=600)

    text(root, 280, 210, ('WORKLOAD GENERATION',), size=22, weight=600, color=COLORS['muted'])
    text(root, 1420, 210, ('DEPENDENCY ADAPTATION',), size=22, weight=600, color=COLORS['muted'])
    text(root, 280, 610, ('PLACEMENT AND TOPOLOGY',), size=22, weight=600, color=COLORS['muted'])
    text(root, 1420, 610, ('SIMULATION AND VALIDATION',), size=22, weight=600, color=COLORS['muted'])
    for connection in CONNECTIONS:
        draw_connection(root, connection)
    for connection in CONNECTIONS:
        if connection.branch_of:
            x, y = connection.points[0]
            element(root, 'circle', cx=x, cy=y, r=5, fill=COLORS[connection.color])
    for box in BOXES:
        draw_box(root, box)
    ET.indent(root, space='  ')
    return root


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path,
                        default=Path(__file__).resolve().with_name('core_architecture.svg'))
    parser.add_argument('--title', default='Core-level integration architecture')
    parser.add_argument('--transparent', action='store_true', help='omit the white background')
    args = parser.parse_args(argv)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    ET.ElementTree(build_svg(title=args.title, transparent=args.transparent)).write(
        args.output, encoding='utf-8', xml_declaration=True)
    print(args.output.resolve())
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
