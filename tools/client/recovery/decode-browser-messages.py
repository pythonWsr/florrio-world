"""Decode captured loopback messages with the established recording codec."""

import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT))

from tools.recording.commands import command_records
from tools.recording.protocol import Codec, Reader, reliable_body
from tools.recording.versions import CURRENT


def decode_messages(document):
    if document["build"] != CURRENT.build_hash:
        raise ValueError("Browser messages do not belong to the current frozen build")
    codec = Codec(build=CURRENT)
    frames = []
    for message in document["messages"]:
        if message["kind"] != "binary":
            raise ValueError("Only binary native browser messages are supported")
        decoded = codec.transform(bytes.fromhex(message["hex"]), "client-to-server")
        frame = {"frame": message["frame"], "logicalHex": decoded.hex(), "records": []}
        if decoded[0] == CURRENT.transport["client_reliable"]:
            epoch, body = reliable_body(decoded, CURRENT.reliable_key)
            commands = command_records(body, CURRENT, "client-to-server")
            if not commands["complete"]:
                raise ValueError(f"Incomplete command stream: {commands}")
            frame["epoch"] = epoch
            for command in commands["records"]:
                row = {
                    "sequence": command["sequence"],
                    "command": command["command"],
                    "name": command["commandName"],
                    "hex": body[command["offset"]:command["endOffset"]].hex(),
                }
                if row["name"] == "settings":
                    blob = command["values"][0]
                    payload = body[blob["offset"]:blob["offset"] + blob["byteLength"]]
                    reader = Reader(payload, build=CURRENT)
                    field, fields, terminated = 0, [], False
                    while reader.offset < len(payload):
                        encoded = reader.varuint()
                        delta = encoded ^ CURRENT.tags["xor_mask"]
                        if delta == 0:
                            terminated = True
                            break
                        field += delta
                        length = reader.varuint()
                        fields.append({"encodedTag": encoded, "field": field,
                                       "hex": reader.take(length).hex()})
                    if not terminated or reader.offset != len(payload):
                        raise ValueError("Settings blob is missing its exact terminator")
                    row.update(payloadHex=payload.hex(), fields=fields)
                frame["records"].append(row)
        frames.append(frame)
    return {"schema": "florr.client-browser-decoded-messages/1",
            "build": CURRENT.build_hash, "frames": frames,
            "source": "Existing tools.recording Codec and command_records, interoperability only."}


if __name__ == "__main__":
    print(json.dumps(decode_messages(json.load(sys.stdin)), separators=(",", ":")))
