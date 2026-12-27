#!/usr/bin/env python3
"""tools/launchertest.py SCHEMA -- is recomplauncher.json right? Needs the package jsonschema. SCHEMA is https://recomplauncher.com/schema/recomplauncher.json

Besides the schema: every option in it has to be known to the game, and every setting in a file has to be read by it.
"""
import json
import pathlib
import re
import sys

import jsonschema

top = pathlib.Path(__file__).resolve().parent.parent
profile = json.loads((top / "recomplauncher.json").read_text(encoding="utf-8"))
schema = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
validator = jsonschema.validators.validator_for(schema)
validator.check_schema(schema)
errors = [f"{'/'.join(map(str, e.absolute_path))}: {e.message}" for e in validator(schema).iter_errors(profile)]

source = "\n".join(p.read_text(encoding="utf-8", errors="replace") for p in (top / "src").rglob("*.cpp"))
arguments = list(profile["start"]["args"])
for setting in profile["settings"]:
    for choice in setting["choices"]:
        arguments += choice.get("args", [])
        for key in choice.get("set", {}):
            section, name = key.split("/")
            if f'"{section}"' not in source or f'"{name}"' not in source:
                errors.append(f"the game does not read the setting {key}")
            if key not in setting["defaults"]:
                errors.append(f"{key} has no default")
for argument in arguments:
    option = argument.split("=")[0]
    if re.match(r"/|--", option) and f'"{option}"' not in source:
        errors.append(f"the game does not know the option {option}")
if profile["start"]["program"][0] != "racers2.exe":
    errors.append("the zip has racers2.exe")

print("\n".join(errors) or "recomplauncher.json: ok")
sys.exit(bool(errors))
