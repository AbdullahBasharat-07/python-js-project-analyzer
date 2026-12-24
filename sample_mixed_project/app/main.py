"""Python side of the mixed sample: starts a Node script and uses a JSON file."""
import json
import subprocess
from app.core import engine

def main():
    with open("data/config.json") as fh:
        cfg = json.load(fh)
    subprocess.run(["node", "tools/build.js"])
    print(engine.run(cfg))

if __name__ == "__main__":
    main()
