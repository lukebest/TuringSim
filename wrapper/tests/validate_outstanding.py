"""Fresh serial rerun of the five failures and two affected node audit cases.

Uses the existing campaign runner's isolation, profiling, checkpoints and safety
guards. Does not resume or overwrite the original 41-case campaign.
"""
import argparse
from datetime import datetime
import json
import sys
from zoneinfo import ZoneInfo

import run_validation_campaign as campaign

OUTSTANDING = ('batch_1', 'parallel_1_8_7', 'parallel_empty_ranks',
               'uneven_batch_sp', 'multicast_sp', 'node_parallel', 'node_bpp')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    names = parser.add_mutually_exclusive_group()
    names.add_argument('--campaign', help='new campaign name')
    names.add_argument('--resume', help='resume this seven-case rerun only')
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--retry-failed', action='store_true')
    parser.add_argument('--case-hours', type=float, default=24)
    args = parser.parse_args()
    if args.resume:
        # The generic runner validates the name before touching paths; repeat
        # that restriction here before inspecting the saved scope.
        import re
        if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_-]{0,63}', args.resume):
            parser.error('invalid campaign name')
        state = json.loads((campaign.PROFILING / args.resume / 'campaign.json').read_text())
        if {case['id'] for case in state['cases']} != set(OUTSTANDING):
            parser.error('this entry point can resume only the seven outstanding cases')
        forwarded = ['--resume', args.resume]
    else:
        name = args.campaign or datetime.now(ZoneInfo('Europe/Zurich')).strftime('outstanding_%Y%m%d_%H%M%S')
        forwarded = ['--campaign', name, '--only', ','.join(OUTSTANDING), '--case-hours', str(args.case_hours)]
    if args.list:
        forwarded.append('--list')
    if args.retry_failed:
        forwarded.append('--retry-failed')
    previous = sys.argv
    try:
        sys.argv = [str(campaign.__file__), *forwarded]
        return campaign.main()
    finally:
        sys.argv = previous


if __name__ == '__main__':
    sys.exit(main())
