Import("env")

import os
import re
import shutil


def export_firmware(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    project_dir = env.subst("$PROJECT_DIR")
    pioenv = env.subst("$PIOENV")

    src_bin = os.path.join(build_dir, "firmware.bin")
    if not os.path.isfile(src_bin):
        print(f"[export_firmware] WARNING: {src_bin} not found, skipping export.")
        return

    out_dir = os.path.join(project_dir, "firmware")
    os.makedirs(out_dir, exist_ok=True)

    dst_name = f"stardrive_{pioenv}.bin"
    dst_bin = os.path.join(out_dir, dst_name)
    shutil.copy2(src_bin, dst_bin)

    size_bytes = os.path.getsize(dst_bin)
    with open(dst_bin, "rb") as fh:
        data = fh.read()
    match = re.search(rb"FW_VER=([0-9]+\.[0-9]+\.[0-9]+)", data)
    fw_ver = match.group(1).decode("ascii") if match else "unknown"

    print(f"[export_firmware] Exported {dst_name} ({size_bytes} bytes, FW_VER={fw_ver}) -> firmware/")


env.AddPostAction("$BUILD_DIR/firmware.bin", export_firmware)
