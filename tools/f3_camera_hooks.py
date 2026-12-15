"""Apply Fallout 3 TU3 gameplay fixes after the generated PPC rewrites."""
import argparse
from pathlib import Path


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Unexpected TU3 code around {old!r}")
    return text.replace(old, new)


def animation(body, addr):
    # Both routines already support lookup without a controller manager. For the
    # interned name variant DB48 also restores r3 before the refcount cleanup.
    reg, label = ("r30", "8285DB48") if addr == "8285DAA0" else ("ctx.r3", "8285DC48")
    load = f"ctx.r3.u64 = REX_LOAD_D_U32({reg}.u32, 120);"
    return replace_once(body, load, load + f"\n\tif (!ctx.r3.u32) goto loc_{label};")


def camera(body, addr):
    # Keep the guest stick and its integer motion flags intact. Add radians only
    # on the regular look path, before its zoom multiplier and rotation limits.
    body = replace_once(body, "REX_FUNC_PROLOGUE();",
                        "REX_FUNC_PROLOGUE();\n\tf3::gyro::LookDelta gyro{};")
    body = replace_once(body, "loc_8267C5D0:", """loc_8267C5D0:
	// Respect the game's look lock and vertical inversion.
	gyro = f3::gyro::ConsumeLook((REX_LOAD_D_U8(r14.u32, 1500) & 2u) == 0,
	                             REX_LOAD_U8(0x83011964u) != 0);""")
    body = replace_once(body, "if (!cr6.eq) goto loc_8267C5F0;",
                        "if (!cr6.eq || gyro.yaw != 0.0f) goto loc_8267C5F0;")
    before, tail = body.split("loc_8267C5F0:")
    tail = replace_once(tail, "f31.f64 = REX_FMULS(ctx.f11.f64, ctx.f0.f64);",
                        "f31.f64 = REX_FMULS(ctx.f11.f64, ctx.f0.f64) + gyro.yaw;")
    x, y = tail.split("loc_8267C748:")
    y = replace_once(y, "if (cr6.eq) goto loc_8267C77C;",
                     "if (cr6.eq && gyro.pitch == 0.0f) goto loc_8267C77C;")
    y = replace_once(y, "ctx.f10.f64 = REX_FMULS(ctx.f11.f64, ctx.f0.f64);",
                     "ctx.f10.f64 = REX_FMULS(ctx.f11.f64, ctx.f0.f64) + gyro.pitch;")
    y = replace_once(y, "loc_8267C77C:",
                     "loc_8267C77C:\n\tif (gyro.yaw != 0.0f || gyro.pitch != 0.0f) goto loc_8267C79C;")
    return before + "loc_8267C5F0:" + x + "loc_8267C748:" + y


def apply(gen):
    pending = {"8285DAA0": animation, "8285DBE8": animation, "8267B440": camera}
    edits = {}
    for path in gen.glob("renut_recomp.*.cpp"):
        text = path.read_bytes().decode("utf8")
        for addr, patch in list(pending.items()):
            start = "DEFINE_REX_FUNC(sub_" + addr + ") {"
            if start not in text:
                continue
            del pending[addr]
            left, rest = text.split(start)
            body, sep, right = rest.partition("\n}")
            tag = "// f3 TU3 hook " + addr
            if tag in body:
                continue
            if not sep:
                raise ValueError("Missing end of " + addr)
            if patch is camera:
                left = '#include "../src/f3_gyro.h"\n' + left
            text = left + start + "\n\t" + tag + patch(body, addr) + sep + right
            edits[path] = text
        if not pending:
            break
    if pending:
        raise ValueError(f"Missing generated functions: {list(pending)}")
    for path, text in edits.items():
        path.write_bytes(text.encode("utf8"))
    print(f"F3 TU3 hooks: {len(edits)} generated files updated")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--gen", type=Path, default=Path(__file__).resolve().parents[1] / "app/generated")
    apply(parser.parse_args().gen)
