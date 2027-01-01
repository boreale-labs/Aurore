#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""tools/ci/summary.py: what failed comes first, and a missing result is said."""
import json
import pathlib
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools" / "ci"))
import summary  # noqa: E402

JUNIT = """<testsuite>
<testcase name="a.passes" time="1.5" status="run"/>
<testcase name="a.breaks" time="70" status="fail"><failure/><system-out>x
check failed: 1 == 2</system-out></testcase>
</testsuite>"""


def job(name, conclusion, minutes=1):
    return {"name": name, "status": "completed" if conclusion else "in_progress", "conclusion": conclusion,
            "html_url": "https://example.org/1", "created_at": "2026-01-01T00:00:00Z",
            "started_at": "2026-01-01T00:00:00Z",
            "completed_at": f"2026-01-01T00:{minutes:02d}:00Z" if conclusion else None,
            "steps": [{"name": "Build", "conclusion": conclusion}]}


with tempfile.TemporaryDirectory() as tmp:
    junit = pathlib.Path(tmp) / "junit.xml"
    junit.write_text(JUNIT, encoding="utf-8")
    text = summary.tests(junit, "1/4")
    assert "❌ 1 of 2 failed" in text and "check failed: 1 == 2" in text and "1 min 10 s" in text, text
    assert "no result" in summary.tests(junit.parent / "absent.xml", "2/4")

    jobs = junit.parent / "jobs.json"
    jobs.write_text(json.dumps([{"jobs": [job("desktop / linux (a)", "success", 3), job("desktop / windows", "failure"),
                                          job("optional / ps5", None), job("ci-ok", None)]}]), encoding="utf-8")
    text = summary.run(jobs, "pr")
    assert "❌ 1 required job failed" in text and "desktop / windows](" in text, text
    assert "Still running" in text and "3 min 00 s · linux (a)" in text, text

    jobs.write_text(json.dumps([{"jobs": [job("desktop / linux", "success"), job("optional / ps5", "failure")]}]),
                    encoding="utf-8")
    text = summary.run(jobs, "")
    assert "every required job passed" in text and "(not required)" in text, text

print("ci summary: ok")
