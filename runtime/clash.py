"""Decode a limited data only YAML document in a separate process"""
import json
import resource
import sys
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent))
import yaml


class Profiles(yaml.BaseLoader):
    def compose_node(self, parent, index):
        event = self.peek_event()
        if event.anchor or getattr(event, 'tag', None) or self.depth >= 16:
            raise ValueError()
        self.nodes += 1
        if self.nodes > 100000:
            raise ValueError()
        self.depth += 1
        node = super().compose_node(parent, index)
        self.depth -= 1
        return node

    def construct_mapping(self, node, deep=False):
        result = super().construct_mapping(node, deep)
        if len(result) != len(node.value):
            raise ValueError()
        return result

    depth = nodes = 0


def convert(data):
    doc = yaml.load(data, Loader=Profiles)
    if not isinstance(doc, dict) or not isinstance(doc.get('proxies'), list):
        raise ValueError()
    return json.dumps({'proxies':doc['proxies'][:3000]}, ensure_ascii=False).encode()


if __name__ == '__main__':
    resource.setrlimit(resource.RLIMIT_AS,(192*1024**2,)*2)
    resource.setrlimit(resource.RLIMIT_CPU,(6,6))
    try:
        payload = sys.stdin.buffer.read(4194305)
        if len(payload)>4194304:
            raise ValueError()
        out = convert(payload)
        if len(out)>4194304:
            raise ValueError()
        sys.stdout.buffer.write(out)
    except Exception:
        sys.exit(1)
