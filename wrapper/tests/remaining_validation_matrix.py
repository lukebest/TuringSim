"""The 20 required cases from remaining_validation.md; no optional extensions."""
from validation_matrix import BASE

SCOPE = 'decode0,decode3,decode4,lm'
UNEVEN = dict(bsz=9, context=129, dp=1, tp=8, sp=7)
EMPTY = dict(bsz=1)
LATER = dict(iteration='decode_last', decode_len=11, simplified=1)


def cases():
    result = []

    def add(name, phase, *, requires=(), **changes):
        result.append(dict(id=name, phase=phase,
                           group='full' if phase == 4 else f'phase{phase}',
                           requires=list(requires), parameters={**BASE, **changes}))

    add('N1_node_baseline', 1, level='node_level')
    add('N2_node_fp8', 1, level='node_level', dtype='fp8')
    add('N3_node_iteration2', 1, level='node_level', iteration='decode2', simplified=0)

    add('C0_scope_mapping', 2, layers=SCOPE, mapping=True)
    add('C1_uneven_fp8', 2, **UNEVEN, dtype='fp8')
    add('C2_uneven_bpp', 2, **UNEVEN, bpp=4096)
    add('C3_uneven_mapping', 2, **UNEVEN, mapping=True)
    add('C4_empty_fp8', 2, **EMPTY, dtype='fp8')
    add('C5_empty_bpp', 2, **EMPTY, bpp=4096)
    add('C6_empty_mapping', 2, **EMPTY, mapping=True)
    add('C7_uneven_scope', 2, **UNEVEN, layers=SCOPE)
    add('C8_empty_scope', 2, **EMPTY, layers=SCOPE)

    add('D1_iter10_scope', 3, **LATER, layers=SCOPE)
    add('D2_iter10_uneven', 3, **LATER, **UNEVEN)
    add('D3_iter10_empty_fp8', 3, **LATER, **EMPTY, dtype='fp8')
    add('D4_iter10_node_bpp', 3, **LATER, level='node_level', bpp=4096)
    add('D5_iter10_interior', 3, iteration='decode10', decode_len=12, simplified=0)

    add('F1_full_baseline', 4, layers='all', mapping=True, requires=('C0_scope_mapping',))
    add('F2_full_uneven', 4, **UNEVEN, layers='all', mapping=True,
        requires=('C1_uneven_fp8', 'C2_uneven_bpp', 'C3_uneven_mapping', 'C7_uneven_scope'))
    add('F3_full_empty', 4, **EMPTY, layers='all', mapping=True,
        requires=('C4_empty_fp8', 'C5_empty_bpp', 'C6_empty_mapping', 'C8_empty_scope'))
    return result
