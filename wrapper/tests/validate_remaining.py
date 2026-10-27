"""Run the remaining 20 validations serially, with profiling and resumable evidence.

Default: 17 targeted checks, then three gated full-model core regressions.
Use --list to preview, --suite small for targeted checks only, or --resume NAME.
Does not include the optional extensions or launch on import.
"""
import sys

import run_validation_campaign as campaign
from remaining_validation_matrix import cases


def main():
    return campaign.main(case_factory=cases, campaign_kind='remaining_v1', description=__doc__)


if __name__ == '__main__':
    sys.exit(main())
