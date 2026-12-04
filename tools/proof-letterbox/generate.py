"""Generate the actual letterbox routine using the hook in the game's config.

Only symbol metadata and configuration are written here. Generated ROM code stays
inside the requested ignored build directory.
"""
import json
from pathlib import Path
import subprocess
import sys
import tomllib


def main() -> None:
    root, output = (Path(arg).resolve() for arg in sys.argv[1:3])
    config = tomllib.loads((root / "us.toml").read_text())
    symbols = tomllib.loads((root / config["input"]["symbols_file_path"]).read_text())
    name = "func_8008EC5C"
    matches = [(section, function) for section in symbols["section"]
               for function in section["functions"] if function["name"] == name]
    hooks = [hook for hook in config["patches"]["hook"] if hook["func"] == name]
    if len(matches) != 1 or len(hooks) != 1:
        raise ValueError("Expected exactly one letterbox routine and production hook")
    section, function = matches[0]
    # The drawer calls this menu-input query. Give it its real symbol so the
    # recompiler does not recursively discover its callees; the proof supplies
    # a controlled result without needing controllers or the runtime.
    query = next(f for f in section["functions"] if f["name"] == "func_8009A3E8")
    output.mkdir(parents=True, exist_ok=True)
    symbol_file = output / "letterbox-symbols.toml"
    symbol_file.write_text("[[section]]\n" + "\n".join(
        f"{key} = {json.dumps(section[key])}" for key in ("name", "rom", "vram", "size")) +
        "\nfunctions = [\n" + "\n".join(
            "{ " + ", ".join(f"{k} = {json.dumps(v)}" for k, v in item.items()) + " },"
            for item in (function, query)) + "\n]\n")
    proof_config = output / "letterbox.toml"
    proof_config.write_text("[input]\n" + "\n".join(
        f"{key} = {json.dumps(value)}" for key, value in {
            "symbols_file_path": str(symbol_file),
            "rom_file_path": str(root / config["input"]["rom_file_path"]),
            "output_func_path": str(output / "generated"),
        }.items()) + '\nuse_absolute_symbols = true\n[patches]\nignored = ["func_8009A3E8"]\n[[patches.hook]]\n' +
        "\n".join(f"{key} = {json.dumps(value)}" for key, value in hooks[0].items()) + "\n")
    subprocess.run([sys.argv[3], str(proof_config)], cwd=root, check=True)


if __name__ == "__main__":
    main()
