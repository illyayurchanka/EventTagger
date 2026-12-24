import array
import json
import math
import os
import pathlib
import subprocess
from contextlib import contextmanager

import pytest
import ROOT

TESTS = pathlib.Path(__file__).resolve().parent
BUILD = pathlib.Path(os.environ.get("EVENTTAGGER_BUILD", TESTS.parent / "build"))
PATHS = json.loads((BUILD / "tests" / "paths.json").read_text())

ROOT.gROOT.SetBatch(True)
for include in PATHS["include_dirs"]:
    ROOT.gInterpreter.AddIncludePath(include)
assert ROOT.gSystem.Load(PATHS["lib"]) >= 0, PATHS["lib"]
for header in ["config/EventTagConfig.hpp", "tag/EventTagLayout.hpp", "format/EventTagFormat.hpp",
               "codec/EventTagCodec.hpp", "input/EventTagInput.hpp", "output/EventTagOutput.hpp",
               "filter/EventTagFilter.hpp",
               "AnalysisTree/Configuration.hpp",
               "AnalysisTree/EventHeader.hpp", "AnalysisTree/Detector.hpp"]:
    assert ROOT.gInterpreter.Declare(f'#include "{header}"'), header

HAS_TASK = bool(PATHS["task_lib"])
if HAS_TASK:
    assert ROOT.gSystem.Load(PATHS["task_lib"]) >= 0, PATHS["task_lib"]
    for header in ["EventTagTask.hpp", "EventTagSelection.hpp", "AnalysisTree/TaskManager.hpp",
                   "AnalysisTree/Cuts.hpp", "AnalysisTree/SimpleCut.hpp"]:
        assert ROOT.gInterpreter.Declare(f'#include "{header}"'), header

cpp = ROOT
AT = ROOT.AnalysisTree
NAN = math.nan

needs_task = pytest.mark.skipif(not HAS_TASK, reason="built with EVENTTAGGER_BUILD_TASK=OFF")
needs_apps = pytest.mark.skipif(not PATHS["apps_dir"], reason="built with EVENTTAGGER_BUILD_APPS=OFF")
needs_root = pytest.mark.skipif(not PATHS["root"], reason="no root executable")


@contextmanager
def raises(message):
    with pytest.raises(Exception) as error:
        yield
    assert message in str(error.value)


def write(path, text):
    path = pathlib.Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)
    return str(path)


def write_file_list(path, files):
    return write(path, "".join(f"{f}\n" for f in files))


def read_config(folder, text, name="config.yaml"):
    return cpp.ReadConfig(write(pathlib.Path(folder) / name, text))


def floats(*values):
    return ("float", list(values))


def doubles(*values):
    return ("double", list(values))


def ints(*values):
    return ("int", list(values))


def bools(*values):
    return ("bool", list(values))


_TYPES = {"float": "float", "double": "double", "int": "int", "bool": "bool"}


def _typed(field):
    return field if isinstance(field, tuple) else ("float", list(field))


def write_tree(path, headers=None, particles=None, tree="rTree", configuration=True, suffix="."):
    branches = [(name, False, fields) for name, fields in (headers or {}).items()]
    branches += [(name, True, fields) for name, fields in (particles or {}).items()]
    sizes = {len(_typed(f)[1]) for _, _, fields in branches for f in fields.values()}
    assert len(sizes) <= 1, f"all fields need the same number of events, got {sizes}"
    n_events = sizes.pop() if sizes else 0

    file = ROOT.TFile.Open(str(path), "RECREATE")
    out = ROOT.TTree(tree, "test tree")
    conf = AT.Configuration("test")
    writers = []
    for name, is_particles, fields in branches:
        det = AT.DetType.kParticle if is_particles else AT.DetType.kEventHeader
        config = AT.BranchConfig(name, det)
        for field, value in fields.items():
            config.AddField[_TYPES[_typed(value)[0]]](field)
        if is_particles:
            data = AT.Particles(config.GetId())
        else:
            data = AT.EventHeader(config.GetId())
            data.Init(config)
        out.Branch(name + suffix, data)
        conf.AddBranchConfig(config)
        writers.append((config, is_particles, data, fields))

    for event in range(n_events):
        for config, is_particles, data, fields in writers:
            row = data
            if is_particles:
                data.ClearChannels()
                row = data.AddChannel(config)
            for field, value in fields.items():
                kind, values = _typed(value)
                v = values[event]
                v = bool(v) if kind == "bool" else int(v) if kind == "int" else float(v)
                row.SetField[_TYPES[kind]](v, config.GetFieldId(field))
        out.Fill()
    out.Write()
    if configuration:
        conf.Write("Configuration")
    file.Close()
    return str(path)


SAMPLE_HEADERS = {
    "SimEventHeader": {
        "b": floats(-1., 0., 1.99, 2., 15.99, 16., NAN, 7.5),
        "psi": doubles(0., 0.5, 1., 1.5, 2., 2.5, 3., 6.),
    },
    "RecEventHeader": {
        "M": ints(0, 49, 50, 99, 100, 399, 1000, 2000),
        "trig": bools(0, 1, 0, 1, 0, 1, 0, 1),
        "E": floats(-5., 0., 10., 20., 30., 40., 50., 60.),
    },
}
SAMPLE_PARTICLES = {"SimParticles": {"w": floats(1., 2., 3., 4., 5., 6., 7., 8.)}}

SAMPLE_AXES = """
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
"""
SAMPLE_TAGS = [101, 10102, 10201, 20202, 80301, 90302, 90501, 40502]


def write_sample(path, first=0, count=None):
    end = None if count is None else first + count
    cut = lambda fields: {k: (t, v[first:end]) for k, (t, v) in fields.items()}
    return write_tree(path, headers={b: cut(f) for b, f in SAMPLE_HEADERS.items()},
                      particles={b: cut(f) for b, f in SAMPLE_PARTICLES.items()})


def read_branch(path, tree, branch):
    file = ROOT.TFile.Open(str(path), "READ")
    assert file and not file.IsZombie(), f"cannot open {path}"
    t = file.Get(tree)
    assert t, f"no tree {tree} in {path}"
    values = [getattr(entry, branch) for entry in t]
    file.Close()
    return values


def read_readme(path):
    file = ROOT.TFile.Open(str(path), "READ")
    assert file and not file.IsZombie(), f"cannot open {path}"
    readme = file.Get(cpp.kReadMe)
    assert readme, f"no {cpp.kReadMe} in {path}"
    stored = readme.GetListOfLines()
    lines = [str(stored.At(i).GetName()) for i in range(stored.GetSize())]
    file.Close()
    return lines


def write_branch(path, tree, branch, leaf, values):
    file = ROOT.TFile.Open(str(path), "RECREATE")
    t = ROOT.TTree(tree, tree)
    value = array.array(leaf, [0])
    t.Branch(branch, value, f"{branch}/{'l' if leaf == 'Q' else 'O'}")
    for v in values:
        value[0] = v
        t.Fill()
    t.Write()
    file.Close()
    return str(path)


def write_tags(path, tags, norms=(1., 1., 1.)):
    write_branch(path, cpp.kTagTree, cpp.kTagBranch, "Q", tags)
    file = ROOT.TFile.Open(str(path), "UPDATE")
    file.WriteObject(cpp.std.vector["double"](norms), cpp.kNorm)
    file.Close()
    return str(path)


def read_tags(path):
    return [int(v) for v in read_branch(path, cpp.kTagTree, cpp.kTagBranch)]


def read_norms(path):
    file = ROOT.TFile.Open(str(path), "READ")
    norms = list(cpp.ReadNorms(file))
    file.Close()
    return norms


def app(name):
    return str(pathlib.Path(PATHS["apps_dir"]) / name)


def root_env():
    env = dict(os.environ)
    lib_path = ":".join(PATHS["lib_dirs"])
    for var in ("DYLD_LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env[var] = lib_path + (":" + env[var] if env.get(var) else "")
    env["ROOT_INCLUDE_PATH"] = ":".join(PATHS["include_dirs"])
    return env


def run(*command, cwd=None):
    done = subprocess.run([str(c) for c in command], cwd=cwd, env=root_env(), capture_output=True, text=True)
    return done.returncode, done.stdout + done.stderr


def run_root(expression, cwd=None):
    done = subprocess.run([PATHS["root"], "-l", "-b", "-q", expression], cwd=cwd, env=root_env(),
                          capture_output=True, text=True)
    return done.returncode, done.stdout + done.stderr
