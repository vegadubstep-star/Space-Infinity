"""Draft final combined ZIP packager, adapted from the verified 0.9.27 format.

This does not start CI or create installers. It refuses to package diagnostic
artifacts, incomplete evidence, mixed revisions/runs, or an unreviewed report.
The release workflow must first produce the inputs documented below.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import plistlib
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

VERSION = "0.9.28"
BANK_VERSION = "0.9.27"
PLATFORMS = ("windows", "macos")
LICENSES = ("ATTRIBUTION.md", "SALAMANDER-CC-BY-3.0.txt", "VSCO-CC0-1.0.txt",
            "DIGITAL_PIANO_PROVENANCE.json", "FLUTE_PROVENANCE.json")


def demand(ok, msg):
    if not ok:
        raise ValueError(msg)


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def jsonread(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def safe_members(z):
    names = z.namelist()
    demand(len(names) == len(set(names)), "duplicate ZIP member")
    for n in names:
        p = PurePosixPath(n)
        demand(not p.is_absolute() and ".." not in p.parts and "\\" not in n, "unsafe archive path")
    demand(z.testzip() is None, "archive CRC failed")
    return set(names)


def pe(header, x64=False):
    demand(header[:2] == b"MZ", "not PE")
    i = struct.unpack_from("<I", header, 0x3c)[0]
    demand(header[i:i+4] == b"PE\0\0", "not PE")
    if x64:
        demand(struct.unpack_from("<H", header, i+4)[0] == 0x8664, "not x64 PE")


def check_bank(bank, expected_sha):
    demand(sha(bank) == expected_sha, "factory bank differs from independently verified 0.9.27 bank")
    with zipfile.ZipFile(bank) as z:
        safe_members(z)
        m = json.loads(z.read("Bank.json"))
        rows = m["presets"]
        demand(m["minimum_version"] == BANK_VERSION and len(rows) == 119, "factory count/version invalid")
        demand(len({r["name"] for r in rows}) == 119 and len({r["file"] for r in rows}) == 119,
               "factory entries duplicated")
        for r in rows:
            demand(hashlib.sha256(z.read(r["file"])).hexdigest() == r["sha256"], "factory entry hash mismatch")


def files(root, platform):
    prefix = f"SPACE_INFINITY_{VERSION}" + ("_Windows_x64" if platform == "windows" else "_macOS_Universal")
    return root / (prefix + ("_Setup.exe" if platform == "windows" else "_Setup.pkg")), root / (prefix + "_VST3.zip")


def check_portable(portable, platform, bank_hash):
    with zipfile.ZipFile(portable) as z:
        names = safe_members(z)
        base = "SPACE INFINITY.vst3/Contents/"
        demand(hashlib.sha256(z.read(base+"Resources/Space-Infinity-Factory-Batch.zip")).hexdigest() == bank_hash,
               "portable bank mismatch")
        for notice in LICENSES:
            demand(base+"Resources/Licenses/"+notice in names, "missing recording license")
        if platform == "windows":
            with z.open(base+"x86_64-win/SPACE INFINITY.vst3") as f:
                pe(f.read(8192), True)
            txt = z.read(base+"Resources/moduleinfo.json").decode("utf-8-sig")
            m = json.loads(re.sub(r'("(?:\\.|[^"\\])*")|,\s*(?=[}\]])', lambda match: match.group(1) or "",txt))
            demand(m["Name"] == "SPACE INFINITY" and m["Version"] == VERSION and len(m["Classes"]) > 0
                   and all(c["Version"] == VERSION for c in m["Classes"]), "wrong Windows VST3 metadata")
        else:
            info = plistlib.loads(z.read(base+"Info.plist"))
            demand(info["CFBundleShortVersionString"] == VERSION, "wrong macOS bundle version")
            with z.open(base+"MacOS/"+info["CFBundleExecutable"]) as f:
                h = f.read(8192)
            magic, n = struct.unpack_from(">II", h)
            demand(magic in (0xcafebabe, 0xcafebabf) and n == 2, "not a two-architecture Mach-O bundle")
            cpus = {struct.unpack_from(">I", h, 8+i*(20 if magic == 0xcafebabe else 32))[0] for i in range(n)}
            demand(cpus == {0x01000007, 0x0100000c}, "missing Intel or ARM slice")


def verify_platform(root, platform, inputs, commit, run_id, bank_hash, review):
    # The native job's provenance must name this exact run, revision and bank.
    prov = jsonread(root/"provenance.json")
    demand(str(prov["workflow_run"]) == run_id and prov["candidate"] == commit and prov["factory_sha256"] == bank_hash,
           f"{platform}: provenance mismatch")
    subprocess.run([sys.executable, str(Path(__file__).with_name("validate_realtime_release_0928.py")),
                    str(root), "--platform", platform, "--commit", commit,
                    "--expected-factory", str(inputs/"ExpectedFactory.json"),
                    "--expected-tests", str(inputs/f"ExpectedTests-{platform}.json"),
                    "--reviewed-audio", str(inputs/f"ReviewedAudio-{platform}.json")], check=True)
    setup, portable = files(root, platform)
    with setup.open("rb") as f:
        if platform == "windows":
            pe(f.read(8192))
        else:
            demand(f.read(4) == b"xar!", "invalid macOS installer")
    demand(sha(setup) == prov["setup_sha256"] and sha(portable) == prov["portable_sha256"],
           f"{platform}: installer or portable bytes changed after native verification")
    check_portable(portable, platform, bank_hash)
    installer_log = root/"audit/INSTALLER_TESTS.txt"
    log = installer_log.read_text(encoding="utf-8-sig", errors="replace")
    phrases = (
        ("4. The installer ran successfully.",
         "7. In-place upgrade removed obsolete files, blocked an in-use module without damage, and preserved owner presets/samples.",
         "8. The uninstaller removed the installed VST3 and kept owner presets/samples.")
        if platform == "windows" else
        ("macOS clean install, replacement and managed-bundle removal: PASS;",
         "macOS user preset and sample preservation across install, replacement and removal: PASS.",
         "arm64", "x86_64", "ad-hoc signed, not notarized."))
    demand(all(s in log for s in phrases), f"{platform}: missing actual installer checks")
    demand(prov["installer_tests_sha256"] == sha(installer_log) and prov["installer_tests_passed"] is True,
           f"{platform}: installer test provenance missing")
    # Bind the report and actual native objective review to exact evidence bytes.
    for name in ("comparison.json", "sample-event-analysis.json", "callback-event-trace-comparison.json", "interleaved/comparison.json"):
        demand(review["evidence"][platform][name] == sha(root/"realtime"/name),
               f"{platform}: unreviewed native evidence {name}")
    for check in ("sample_continuity", "dry_tone_and_stereo", "aliasing_and_harmonics",
                  "project_state_compatibility", "no_hidden_quality_reduction"):
        item = review["checks"][platform][check]
        demand(item["passed"] is True and bool(item["basis"].strip()), f"{platform}: {check} not reviewed/passed")
    return {"platform":platform, "commit":commit, "workflow_run":run_id,
            "factory_sha256":bank_hash, "setup_sha256":sha(setup),
            "portable_sha256":sha(portable), "native_ctest_passed":len(jsonread(inputs/f"ExpectedTests-{platform}.json")),
            "native_factory_passed":119}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--release-root", type=Path, default=Path("release"))
    ap.add_argument("--commit", required=True)
    ap.add_argument("--run-id", required=True)
    args = ap.parse_args()
    root = args.release_root
    demand(re.fullmatch(r"[0-9a-f]{40}", args.commit) is not None and args.run_id.isdigit(),
           "invalid source/run identity")
    inputs = root/"input"
    bank = inputs/"Factory.zip"
    expected = jsonread(inputs/"VerifiedFactoryBank.json")
    demand(expected["version"] == BANK_VERSION and expected["preset_count"] == 119,
           "independent earlier bank verification missing")
    bank_hash = expected["sha256"]
    demand(re.fullmatch(r"[0-9a-f]{64}",bank_hash) is not None, "invalid bank hash")
    check_bank(bank, bank_hash)
    review_path = inputs/"ReleaseReview.json"
    review = jsonread(review_path)
    demand(review["candidate"] == args.commit and str(review["workflow_run"]) == args.run_id,
           "release review from wrong run")
    manual = inputs/f"Space-Infinity-{VERSION}-User-Manual.pdf"
    report = inputs/f"Space-Infinity-{VERSION}-Performance-Report.pdf"
    for p in (manual,report):
        with p.open("rb") as f:
            demand(f.read(5) == b"%PDF-", f"not a PDF: {p.name}")
        demand(sha(p) == review["document_sha256"][p.name], f"unreviewed documentation: {p.name}")
    required_reports=("DSP-Architecture-Audit.md","CPU-Root-Cause-Analysis.md",
        "DSP-Research-Report.md","CPU-Benchmark-Before-After.csv","Oscillator-Quality-Analysis.md",
        "Unison-Performance-Report.md","Factory-Preset-Audit.md","Regression-Test-Results.md",
        "Sample-Continuity-Report.md","Project-Compatibility-Report.md")
    for name in required_reports:
        p=inputs/"reports"/name
        demand(p.is_file() and p.stat().st_size>0 and sha(p)==review["document_sha256"][name],
               f"missing or unreviewed required engineering report: {name}")
    # Distinguish real host audition from native automated fixtures.
    for k in ("human_listening", "DAW_playback"):
        demand(review[k]["status"] in ("performed", "not_performed") and bool(review[k]["details"].strip()),
               "audition/DAW limitations not explicitly documented")

    # Absolutely no ZIP is created before BOTH full native gates and objective
    # review pass. Do not supply synthetic provenance to make this gate pass.
    proofs = [verify_platform(root/p,p,inputs,args.commit,args.run_id,bank_hash,review) for p in PLATFORMS]
    entries = {"Factory/Space-Infinity-Factory-Batch.zip":bank,
               "Documentation/"+manual.name:manual, "Documentation/"+report.name:report,
               "Documentation/ReleaseReview.json":review_path}
    for name in required_reports:
        entries["Documentation/Engineering/"+name]=inputs/"reports"/name
    for platform in PLATFORMS:
        for p in sorted((root/platform).rglob("*")):
            demand(not p.is_symlink(), "unexpected symlink in native evidence")
            if p.is_file():
                entries[platform+"/"+p.relative_to(root/platform).as_posix()] = p
    for p in sorted((inputs/"qa/Audition-MIDI").glob("*.mid")):
        entries["Audition MIDI/"+p.name] = p
    readme = f"""SPACE INFINITY {VERSION} — WINDOWS + MAC — PRIVATE TEST RELEASE
Close all DAWs before installing. Read the PDF manual first.
Windows: use the Windows x64 .exe installer or the portable VST3 bundle.
macOS: use the universal .pkg or portable VST3; ad-hoc signed, package unsigned and not notarized.
Do not disable security protections. Both Mach-O slices checked; executed tests apply to runner architecture.
119 unchanged factory states. Full native evidence and actual timing/audio comparisons are included.
Human listening: {review['human_listening']['status']}; DAW playback: {review['DAW_playback']['status']}.
See the performance report for actual measured limitations.
Source commit {args.commit}; Actions run {args.run_id}.
"""
    hashes = {n:sha(p) for n,p in entries.items()}
    proof_bytes = json.dumps(proofs,indent=2).encode()
    readme_bytes = readme.encode()
    hashes["Native-Provenance.json"] = hashlib.sha256(proof_bytes).hexdigest()
    hashes["READ ME FIRST.txt"] = hashlib.sha256(readme_bytes).hexdigest()
    checks = "".join(f"{digest}  {name}\n" for name,digest in sorted(hashes.items()))
    output = root/f"Space-Infinity-{VERSION}-Windows-Mac-Complete.zip"
    demand(not output.exists(), "refusing to overwrite existing combined release")
    tmp_path = None
    try:
        with tempfile.NamedTemporaryFile(dir=root,prefix=".verified-package-",suffix=".tmp",delete=False) as tmp:
            tmp_path = Path(tmp.name)
        with zipfile.ZipFile(tmp_path,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True) as z:
            for n,p in entries.items():
                z.write(p,n)
            z.writestr("Native-Provenance.json",proof_bytes)
            z.writestr("READ ME FIRST.txt",readme_bytes)
            z.writestr("SHA256SUMS.txt",checks)
        with zipfile.ZipFile(tmp_path) as z:
            demand(safe_members(z) == set(hashes)|{"SHA256SUMS.txt"}, "combined archive contents inconsistent")
            for n,digest in hashes.items():
                with z.open(n) as f:
                    demand(hashlib.file_digest(f,"sha256").hexdigest() == digest, f"combined digest mismatch: {n}")
        os.replace(tmp_path,output)
        print(f"Complete ZIP: {output}, SHA256 {sha(output)}")
    finally:
        if tmp_path is not None and tmp_path.exists():
            tmp_path.unlink()


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError, struct.error, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        sys.exit(f"RELEASE PACKAGE REFUSED: {exc}")
