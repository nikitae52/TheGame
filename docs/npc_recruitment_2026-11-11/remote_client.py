"""Send a local script to the already running FriendGame editor."""
import argparse
import json
from pathlib import Path
import sys
import time

sys.path.insert(0, r"C:\Program Files\Epic Games\UE_5.8\Engine\Plugins\Experimental\PythonScriptPlugin\Content\Python")
import remote_execution

parser = argparse.ArgumentParser()
parser.add_argument("script", nargs="?")
args = parser.parse_args()
client = remote_execution.RemoteExecution()
try:
    client.start()
    time.sleep(3)
    nodes = client.remote_nodes
    print(json.dumps({"nodes": nodes}, ensure_ascii=False), flush=True)
    if args.script:
        matches = [n for n in nodes if "FriendGame" in json.dumps(n)]
        if len(matches) != 1:
            raise RuntimeError("Expected exactly one running FriendGame editor")
        client.open_command_connection(matches[0]["node_id"])
        script_path = Path(args.script).resolve().as_posix()
        reply = client.run_command("exec(compile(open(" + repr(script_path) + ", encoding='utf-8').read(), " + repr(script_path) + ", 'exec'))")
        print(json.dumps(reply, ensure_ascii=False), flush=True)
        if not reply.get("success"):
            sys.exit(1)
finally:
    client.stop()
