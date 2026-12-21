"""Verify the compiled C++ plugin binary loads and executes identically in Python."""

from __future__ import annotations

import pathlib
import sys

import lmflow


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: python3 tests/python_smoke.py <path-to-plugin>", file=sys.stderr)
        return 2

    plugin_path = pathlib.Path(sys.argv[1]).resolve()
    lmflow.load_plugin(plugin_path)
    # Idempotent reload check.
    lmflow.load_plugin(plugin_path)

    yaml_text = """
nodes:
  - name: threshold
    kernel: ThresholdKernel
    input_ports: [raw]
    output_ports: [tagged]
    options: { threshold: 15, scale: 3 }

  - name: router
    type: route
    input_ports: [tagged]
    output_ports: [above, below]
    mode: first
    routes:
      - to: above
        when: { metadata: above_threshold, op: eq, value: true }
      - to: below
        default: true

input_ports: [raw]
output_ports: [above, below]
"""

    above_vals: list[tuple[int, int]] = []
    below_vals: list[tuple[int, int]] = []
    with lmflow.Graph.from_yaml(yaml_text) as graph:
        above_poller = graph.add_poller("above")
        below_poller = graph.add_poller("below")
        graph.start()

        inp = graph.input("raw")
        for i in range(8):
            inp.send(i, ts=i)
        inp.close()

        while (pkt := above_poller.next()) is not None:
            above_vals.append((pkt.as_int(), pkt.metadata("delta")))
        while (pkt := below_poller.next()) is not None:
            below_vals.append((pkt.as_int(), pkt.metadata("delta")))
        graph.wait_done()

    assert above_vals == [(15, 0), (18, 3), (21, 6)], f"unexpected above: {above_vals}"
    assert below_vals == [(0, -15), (3, -12), (6, -9), (9, -6), (12, -3)], f"unexpected below: {below_vals}"
    print(f"python_smoke: OK ({len(above_vals)} above, {len(below_vals)} below)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
