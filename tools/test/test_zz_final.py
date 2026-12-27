"""Runs last (pytest takes files in name order): a clean automation record.

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import os


def test_zz_no_failed_commands(g):
    """Runs last: the runner rejected none of this session's commands."""
    failed = os.path.join(g.a.dir, "failed")
    names = sorted(os.listdir(failed)) if os.path.isdir(failed) else []
    assert not names, "%d automation commands failed: %s" % (len(names), names[:5])
