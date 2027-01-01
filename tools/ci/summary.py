#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""The job summaries of the CI, as Markdown on stdout.

  tests <junit.xml>  one shard of ctest: the verdict, what failed, the slowest
  run <jobs.json>    the whole run, from GitHub's jobs (gh api --paginate --slurp)

Read on a phone first: the verdict in the title, then what failed as short
lists, no table wider than three columns, the figures last.
"""
import argparse
import datetime
import json
import xml.etree.ElementTree as ET

OK, FAIL, SKIP, WAIT = "✅", "❌", "⏭️", "⏳"
FAILED = ("failure", "cancelled", "timed_out")


def duration(seconds):
    seconds = int(round(seconds))
    return f"{seconds // 60} min {seconds % 60:02d} s" if seconds >= 60 else f"{seconds} s"


def code(text):
    return "`" + str(text).replace("`", "'").replace("|", "\\|") + "`"


def details(title, body):
    return f"<details><summary>{title}</summary>\n\n{body}\n\n</details>"


def tests(path, shard):
    title = f"## 🧪 Tests {shard}".rstrip()
    try:
        cases = ET.parse(path).getroot().iter("testcase")
        cases = [(c.get("name", ""), float(c.get("time") or 0), c) for c in cases]
    except (OSError, ET.ParseError):
        return f"{title}: {FAIL} no result (see the job log)\n"
    failed, skipped = [], 0
    for name, seconds, case in cases:
        if case.find("failure") is not None or case.get("status") == "fail":
            lines = (case.findtext("system-out") or "").strip().splitlines()
            why = next((line for line in lines if "fail" in line.lower() or "ERROR" in line), lines[-1] if lines else "")
            failed.append((name, seconds, why.strip()[:200]))
        elif case.find("skipped") is not None:
            skipped += 1
    passed = len(cases) - len(failed) - skipped
    verdict = f"{FAIL} {len(failed)} of {len(cases)} failed" if failed else f"{OK} {passed} passed"
    out = [f"{title}: {verdict}", ""]
    for name, seconds, why in failed:
        out.append(f"- **{code(name)}** ({duration(seconds)})" + (f": {code(why)}" if why else ""))
    if failed:
        out.append("")
    slowest = sorted(cases, key=lambda c: -c[1])[:8]
    rows = "\n".join(f"| {code(name)} | {duration(seconds)} |" for name, seconds, _ in slowest)
    out += [details("Slowest", "| Test | Time |\n|---|---:|\n" + rows), ""]
    figures = [f"{duration(sum(c[1] for c in cases))} of tests"]
    if skipped:
        figures.append(f"{skipped} skipped")
    out.append("<sub>" + " · ".join(figures) + "</sub>")
    return "\n".join(out) + "\n"


def when(stamp):
    return datetime.datetime.fromisoformat(stamp.replace("Z", "+00:00")) if stamp else None


def seconds_of(job):
    start, end = when(job.get("started_at")), when(job.get("completed_at"))
    return (end - start).total_seconds() if start and end else 0


def run(path, mode):
    with open(path, encoding="utf-8") as f:
        pages = json.load(f)
    # ci-ok is the job writing this
    jobs = [j for page in pages for j in page["jobs"] if j["name"] != "ci-ok"]
    failed = [j for j in jobs if j.get("conclusion") in FAILED]
    required_failed = [j for j in failed if not j["name"].startswith("optional /")]
    running = [j for j in jobs if j.get("status") != "completed"]
    ran = [j for j in jobs if j.get("conclusion") not in (None, "skipped")]
    if required_failed:
        verdict = f"{FAIL} {len(required_failed)} required job{'s' if len(required_failed) > 1 else ''} failed"
    else:
        verdict = f"{OK} every required job passed"
    out = [f"## 🌅 Aurore: {verdict}", ""]
    for job in failed:
        step = next((s["name"] for s in job.get("steps", []) if s.get("conclusion") in FAILED), "")
        optional = " (not required)" if job["name"].startswith("optional /") else ""
        out.append(f"- {FAIL} [{job['name']}]({job['html_url']}){optional}" + (f": {step}" if step else ""))
    if failed:
        out.append("")
    if running:
        out += [f"{WAIT} Still running, not required: " + ", ".join(code(j["name"]) for j in running), ""]

    families = {}
    for job in ran:
        families.setdefault(job["name"].split(" / ")[0], []).append(job)
    rows = []
    for family, group in sorted(families.items()):
        if family == "changes":
            continue
        bad = sum(j.get("conclusion") in FAILED for j in group)
        done = sum(j.get("conclusion") == "success" for j in group)
        longest = max(group, key=seconds_of)
        rows.append(f"| {family} | {FAIL + ' ' + str(bad) if bad else OK} {done}/{len(group)} | "
                    f"{duration(seconds_of(longest))} · {longest['name'].split(' / ')[-1].replace('|', ' ')} |")
    out += ["| Family | Jobs | Longest |", "|---|---|---|", *rows, ""]

    slowest = sorted((j for j in ran if seconds_of(j)), key=seconds_of, reverse=True)
    listing = "\n".join(f"- [{j['name']}]({j['html_url']}): {duration(seconds_of(j))}" for j in slowest)
    out += [details(f"Every job, longest first ({len(slowest)})", listing), ""]

    starts = [when(j["created_at"]) for j in jobs if j.get("created_at")]
    ends = [when(j["completed_at"]) for j in ran if j.get("completed_at")]
    figures = [f"mode {code(mode)}"] if mode else []
    if starts and ends:
        figures.append(f"{duration((max(ends) - min(starts)).total_seconds())} from first to last")
    figures.append(f"{duration(sum(seconds_of(j) for j in ran))} of machines")
    out.append("<sub>" + " · ".join(figures) + "</sub>")
    return "\n".join(out) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("tests")
    p.add_argument("junit")
    p.add_argument("--shard", default="")
    p = commands.add_parser("run")
    p.add_argument("jobs")
    p.add_argument("--mode", default="")
    a = parser.parse_args(argv)
    print(tests(a.junit, a.shard) if a.command == "tests" else run(a.jobs, a.mode), end="")


if __name__ == "__main__":
    main()
