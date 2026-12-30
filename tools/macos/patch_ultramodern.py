"""Build an arm64 macOS copy of the locked ultramodern events.cpp (OmskInfo)."""
import argparse
from pathlib import Path


def patch_events(source):
    # Upstream reports the RSP as finished before RT64 reads the display list.
    # On Apple Silicon, Tetrisphere can then reuse those buffers while RT64 is
    # still reading them: magenta garbage and a stuck game at level ends.
    # Report it once RT64 has processed the display list.
    early = "                sp_complete();\n                ultramodern::measure_input_latency();"
    send = "                renderer_context->send_dl(&task_action->task);"
    finish = "                dp_complete();\n                // TODO hook the parsed event"
    if (any(source.count(marker) != 1 for marker in (early, send, finish))
            or not source.index(early) < source.index(send) < source.index(finish)):
        raise ValueError("unexpected ultramodern graphics task sequence")
    source = source.replace(early, "                ultramodern::measure_input_latency();")
    return source.replace(finish, "                sp_complete();\n" + finish)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ultramodern", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    source = (args.ultramodern / "src/events.cpp").read_text(encoding="utf-8")
    args.output.mkdir(parents=True, exist_ok=True)
    target = args.output / "events.cpp"
    patched = patch_events(source)
    if not target.exists() or target.read_text(encoding="utf-8") != patched:
        target.write_text(patched, encoding="utf-8")


if __name__ == "__main__":
    main()
