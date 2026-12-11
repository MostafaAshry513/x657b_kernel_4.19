# VENDOR PORT PLAN — X657B / MT6761 on the 4.19.325 kernel

**Status: plan only.** Nothing in this document has been applied to any image.
No vendor image has been built and nothing has been flashed.

- Kernel side assumed here: branch `bringup/conn-infra`, HEAD `ea2e19a98`,
  candidate image T10 (md5 `19f09d6daed7caa9db915df48b888305`).
- Vendor side analysed: stock `vendor.img` from the 2022-11-21 X657B package
  (318,767,104 bytes, ext4), plus `/system` and the stock ramdisk for the
  init side.
- Stock kernel referenced: `4.19.127-gaff2307ea494-dirty` (Transsion build
  `#1 SMP PREEMPT Mon Nov 21 19:17:50 CST 2022`).

---

## 1. How the stock vendor brings the drivers up today

Every connectivity/audio/perf driver on this device is a loadable module in
`/vendor/lib/modules`, and every one of them is loaded by an explicit `insmod`
line in a vendor `.rc` file. Nothing auto-loads.

Evidence for "nothing auto-loads":

| Check | Result |
|---|---|
| `/lib/modules` in `/system` | does not exist (`debugfs` lookup fails) |
| `init.rc` (system) | writes `"\n"` to `/proc/sys/kernel/modprobe` in `early-init`, with the comment "Android doesn't need kernel module autoloading, and it causes SELinux denials" |
| who reads `modules.load` | nothing at boot; the only binaries containing that string are `toolbox`/`toybox_vendor` (the `modprobe` applet) |

So `modules.load`, `modules.dep`, `modules.alias` and `modules.softdep` are
inert data on this device. The load path is:

```
init.rc early-init
  └─ modprobe -a -d /vendor/lib/modules helloworld.ko mt6357-accdet.ko trace_mmstat.ko   (init.project.rc)
on boot
  ├─ insmod wmt_drv.ko        (init.wmt_drv.rc)      → creates /dev/wmtdetect
  └─ insmod fpsgo.ko          (init.mt6761.rc)
service wmt_loader (class early_hal, oneshot)
  └─ ioctl(/dev/wmtdetect, COMBO_IOCTL_DO_MODULE_INIT) → sets vendor.connsys.driver.ready=yes
on property:vendor.connsys.driver.ready=yes
  ├─ insmod wmt_chrdev_wifi.ko, insmod wlan_drv_${ro.vendor.wlan.gen}.ko, start wlan_assistant
  ├─ insmod bt_drv.ko, chown bluetooth /proc/driver/bt_dbg
  ├─ insmod gps_drv.ko
  └─ insmod fmradio_drv.ko
```

`wmt_loader` itself never touches a `.ko`; it only opens `/dev/wmtdetect`,
sends the ioctl, and sets the property. That is why a failed `insmod` does not
stop connectivity, but a failed ioctl does.

### The 11 modules

| module | size | what it provides | in-tree equivalent (all built-in, see §3) |
|---|---:|---|---|
| `kheaders.ko` | 12,122,580 | on-device module build support | none needed |
| `wmt_drv.ko` | 1,077,672 | WMT/STP core, `/dev/wmtdetect`, `/dev/stpwmt` | `CONFIG_MTK_COMBO_CHIP_CONSYS_6761=y` (legacy `common/` stack) |
| `wmt_chrdev_wifi.ko` | 22,292 | `/dev/wmtWifi` char device | `CONFIG_MTK_COMBO_WIFI=y` (`wlan/adaptor`) |
| `wlan_drv_gen4m.ko` | 2,822,572 | the actual Wi-Fi driver | `CONFIG_MTK_COMBO_WIFI=y` (`wlan/core/gen4m`) |
| `bt_drv.ko` | 38,052 | Bluetooth, `/dev/stpbt` | `CONFIG_MTK_COMBO_BT=y` (+ `MTK_BTIF=y`) |
| `gps_drv.ko` | 33,400 | GPS, `/dev/stpgps`, `/dev/gps_emi` | `CONFIG_MTK_COMBO_GPS=y` |
| `fmradio_drv.ko` | 274,444 | FM radio, `/dev/fm` | `CONFIG_MTK_FMRADIO=y` + `MTK_FM_CHIP="MT6631_FM"` |
| `mt6357-accdet.ko` | 54,104 | headset detection | `CONFIG_SND_SOC_MT6357_ACCDET=y` |
| `trace_mmstat.ko` | 23,712 | mmstat tracing | `CONFIG_MMSTAT_TRACER=y` |
| `fpsgo.ko` | 27,736 | MTK FPS governor | `CONFIG_MTK_FPSGO_V3=y` |
| `met.ko` | 3,364 | factory/meta test hook | none; not needed for a normal boot |

---

## 2. Why the stock modules can never load on our kernel

This is not a tuning problem; it is a hard ABI refusal.

1. **vermagic.** All 11 modules carry the identical string
   `4.19.127-gaff2307ea494-dirty SMP preempt mod_unload modversions ARMv7 p2v8`.
   Our build is `4.19.325-cip124-st8`. `load_module()` compares the whole
   string and rejects a mismatch before anything else runs.
2. **Symbol CRCs.** Both kernels are built with `CONFIG_MODVERSIONS=y`. The
   stock modules ask for `module_layout` CRC `0x393d41a8`; our vmlinux exports
   `0x5fdd3d5f`. Even if vermagic were forced equal, every symbol CRC check
   would still fail.

Consequences:

- Patching vermagic in the `.ko` (a hex edit) gets past check 1 and then dies
  on check 2. It cannot work.
- Rebuilding the modules from our tree with `=m` would produce modules that
  match our kernel, but every one of them already has an in-tree source in this
  tree, so the built-in route is strictly simpler.
- **Every function the vendor needs must be `=y`.** That is already the case
  (§3).

---

## 3. What is already built in (verified offline, no device)

Build tree: `/tmp/scratch/out` from branch `bringup/conn-infra`.

| evidence | result |
|---|---|
| `.ko` files produced by the build | 0 |
| `built-in.a` present for connectivity subdirs | `common/`, `bt/mt66xx/legacy/`, `gps/`, `fmradio/`, `wlan/adaptor/`, `wlan/core/gen4m/` — all present |
| `out/.config` | `MTK_COMBO=y`, `MTK_COMBO_CHIP_CONSYS_6761=y`, `MTK_COMBO_BT=y`, `MTK_COMBO_GPS=y`, `MTK_COMBO_WIFI=y`, `MTK_FMRADIO=y`, `MTK_FM_CHIP="MT6631_FM"`, `MTK_FPSGO_V3=y`, `SND_SOC_MT6357_ACCDET=y`, `MMSTAT_TRACER=y` |
| `conninfra/` subdir | **not built** — the tree uses the legacy `common/` WMT stack, same as the stock kernel |

### Device-node contract

The vendor userspace opens these nodes by name; each one is created by the
built-in driver that replaced the module:

| node | vendor consumer | created by | present in our vmlinux |
|---|---|---|---|
| `/dev/wmtdetect` | `wmt_loader` | `wmt_detect.c`, misc device name `"wmtdetect"`, registered from `module_init` (before userspace) | yes |
| `/dev/wmtWifi` | Wi-Fi HAL | `wlan/adaptor` | yes |
| `/dev/stpbt` | Bluetooth stack | `bt_drv` | yes |
| `/dev/stpgps` | GPS HAL | `gps_drv` | yes |
| `/dev/stpwmt` | connsys tools | `wmt_drv` | yes |
| `/dev/gps_emi` | GPS HAL | `gps_drv` | yes |
| `/dev/fm` | FM HAL | `fmradio_drv` | yes |
| `/proc/driver/wmt_user_proc` | `init_connectivity.rc` writes | `wmt_user_proc.c` (`procname "driver/wmt_user_proc"`) | yes |
| `/dev/stpfgd` | `meta_tst`, `factory`, `libcustom_nvram.so` | not in our tree | **no — and not in the stock kernel either** |

Note on `/dev/stpfgd`: absent from both kernels, so it is not a regression. It
is used only by factory/meta tools, not by a normal boot.

Note on `/proc/driver/conninfra_dbg`: `init_connectivity.rc` writes to it when
`vendor.connsys.driver.ready` flips. The string is absent from the stock
`wmt_drv.ko` too, so that write already fails on stock. Harmless.

---

## 4. The change plan

### Step 0 — flash the kernel alone, vendor untouched (no vendor change at all)

This is the first real test and it needs no vendor work: the stock vendor
image plus the new kernel. What must be true for the vendor side to work is
exactly what Step 0 measures.

If the phone boots with the stock vendor and connectivity works, the rest of
this document is cleanup. If it does not, nothing below will fix it.

### Step 1 — comment out the `insmod`/`modprobe` lines that now target built-in drivers

Low risk, cosmetic in effect, but it makes the dependency explicit and removes
seven failed `insmod` calls plus one `modprobe` (which resolves two more
modules) from every boot.

| file (under `/vendor/etc/init/`) | line | command to comment out | if not changed |
|---|---:|---|---|
| `init.wmt_drv.rc` | 2 | `insmod /vendor/lib/modules/wmt_drv.ko` | init logs one load failure |
| `init.wlan_drv.rc` | 4 | `insmod .../wmt_chrdev_wifi.ko` | same |
| `init.wlan_drv.rc` | 5 | `insmod .../wlan_drv_${ro.vendor.wlan.gen}.ko` | same |
| `init.bt_drv.rc` | 3 | `insmod .../bt_drv.ko` | same |
| `init.gps_drv.rc` | 4 | `insmod .../gps_drv.ko` | same |
| `init.fmradio_drv.rc` | 4 | `insmod .../fmradio_drv.ko` | same |
| `hw/init.mt6761.rc` | 1176 | `insmod .../fpsgo.ko` | same |
| `hw/init.project.rc` | 6 | `exec_background ... modprobe -a -d /vendor/lib/modules helloworld.ko mt6357-accdet.ko trace_mmstat.ko` | `helloworld.ko` is already missing on stock, so this line already fails today |
| `hw/factory_init.rc` | 41 | `insmod .../mt6357-accdet.ko` (factory mode only) | same |

What must **not** be commented out in the same blocks, because they are on the
same trigger and carry the real work:

- `init.wlan_drv.rc:6` `start wlan_assistant`
- `init.bt_drv.rc:4` `chown bluetooth bluetooth /proc/driver/bt_dbg`

Meta/factory variants (`hw/meta_init.connectivity.rc`,
`hw/factory_init.connectivity.rc`) also insmod `conninfra.ko`, a file that does
not exist in `/vendor/lib/modules` on stock either. Leave them alone; they
already fail and they only run in meta/factory mode.

**Effect of not doing Step 1 at all:** none functionally. `insmod` of a
driver that is built into the kernel returns `EEXIST`, init logs it and carries
on with the next command in the block. This is why Step 1 is P2, not P0.

### Step 2 — (optional) delete the dead `.ko` files

Removing the 10 unloadable modules from `/vendor/lib/modules` frees about
16 MB and removes a trap for anyone later reading `modules.load`.
`modules.load`/`modules.dep`/`modules.alias` should then be trimmed to match,
or deleted outright, since nothing reads them (§1).

**Effect of not doing Step 2:** nothing. The files just never load.

### Step 3 — do not touch these (they are now load-bearing)

| item | why |
|---|---|
| `service wmt_loader` / `service wmt_launcher` in `init_connectivity.rc` | the only userspace trigger for connsys init; also what sets `vendor.connsys.driver.ready` |
| the `on property:vendor.connsys.driver.ready=yes` blocks | they start `wlan_assistant`, chown `bt_dbg`, and write `wmt_user_proc` |
| every file in `/vendor/firmware` (23 files, incl. `WIFI_RAM_CODE_soc1_0_1_1.bin`, `soc1_0_ram_wifi_1_1_hdr.bin`, `soc1_0_patch_mcu_1_1_hdr.bin`, `mt6631_fm_v1_patch.bin`, `mt6631_fm_v1_coeff.bin`, `BT_FW.cfg`, `WMT_SOC.cfg`, `wifi.cfg`) | the built-in drivers still request firmware by exact name; the kernel loads it from `/vendor/firmware` through the userspace fallback |

### Step 4 — SELinux: no change needed

`vendor_file_contexts` already labels the nodes by path, so the same node names
created by the built-in drivers get the same labels automatically:

```
/dev/stpbt(/.*)?    u:object_r:stpbt_device:s0
/dev/stpgps(/.*)?   u:object_r:stpgps_device:s0
/dev/wmtWifi(/.*)?  u:object_r:wmtWifi_device:s0
```

Removing module loading removes the only user of the `vendor_modprobe` domain;
nothing else references it. No `vendor_sepolicy.cil` edit, no
`precompiled_sepolicy` rebuild, no `plat_sepolicy_vers` change.

**If not changed:** nothing. This section exists so nobody rebuilds the policy
"to be safe" and breaks the vendor image's signature chain.

### Step 5 — properties: no change needed

`vendor.connsys.driver.ready=no` stays as the initial value (it is set to `yes`
by `wmt_loader`). `ro.vendor.wlan.gen=gen4m` only shapes the `insmod` path in
Step 1. `persist.vendor.connsys.*` are consumed by the driver and by the
coredump triggers, unchanged.

---

## 5. Anything in the vendor that assumes a specific kernel version

| item | what it does | verdict |
|---|---|---|
| `.ko` vermagic + CRCs | §2 | the reason for the whole port |
| `/proc/version` read by `aee_aedv`, `aee_dumpstatev`, `factory`, `libstorage_otp.so` | records the kernel version in crash/OTP logs | benign: read for logging, not for a version gate |
| `/proc/driver/conninfra_dbg` write | coredump mode | node does not exist on stock either |
| `ro.logd.kernel=false` in `default.prop` | kernel log not forwarded to logd | unchanged; on-device diagnosis still needs `dmesg`/pstore |

No vendor binary was found that gates behaviour on `uname -r` or on a kernel
version string.

---

## 6. Ordering summary

1. **Step 0** — kernel alone, stock vendor. No vendor work. This is the gate.
2. **Step 1** — comment the dead `insmod` lines (vendor image).
3. **Step 2** — drop the `.ko` files (same vendor image as Step 1).
4. Nothing else.

Vendor changes only make sense after Step 0 passes, and they all live in the
same partition, so Steps 1 and 2 belong in one vendor image, not two.

---

## 7. What still needs the device

Ranked by how badly it would hurt:

1. **`vendor.connsys.driver.ready` never becomes `yes`.** If `wmt_loader`'s
   ioctl fails, the property-triggered blocks never run: no `wlan_assistant`,
   no `bt_dbg` chown. The kernel does have a self-init fallback 20 s after boot
   (`builtin_init_delay_ms=20000`), so Wi-Fi can still come up late, but the
   vendor side would be visibly out of order.
2. **The chip id the kernel takes from the ioctl.** The built-in path calls
   `do_connectivity_driver_init(arg)` with the value `wmt_loader` passes, not
   with `wmt_plat_get_soc_chipid()`. `wmt_loader` does call
   `COMBO_IOCTL_SET_CHIP_ID` first, so the value is very likely right, but it
   is an assumption about a closed-source binary. A one-line kernel change
   (ignore `arg`, use `wmt_plat_get_soc_chipid()` as the self-init work already
   does) removes the assumption. It is prepared and pushed on branch
   `fix/wmt-builtin-chipid` (commit `a4b4f85ac`), not built and not merged: it
   is only worth building if the device shows connectivity not initialising.
3. **`/dev/wmtWifi` created but the Wi-Fi HAL cannot use it.** Firmware
   download happens in `wlan_drv_gen4m`; a missing or misnamed firmware file
   shows up as a driver init failure, not as a vendor problem.
4. **Bluetooth.** `/dev/stpbt` and `/proc/driver/bt_dbg` must both exist before
   `bluetooth` starts.

## 8. Device checks (TWRP terminal, no adb needed)

**TWRP runs its own kernel.** Recovery is a separate image with its own kernel,
so inside TWRP `/dev`, `/proc` and `/sys` describe the TWRP kernel, not the one
being tested, and `dmesg` in TWRP is TWRP's log. Nothing you `ls` in TWRP proves
anything about the Android boot.

The only window into the Android boot without adb is pstore, which survives the
reboot because the boot DTB carries a ramoops region.

So the sequence is: boot Android normally with the new kernel, let it sit for
one to two minutes, then reboot into TWRP and read pstore.

```
ls /sys/fs/pstore/
head -3 /sys/fs/pstore/console-ramoops-0
grep -iE "wmt|connsys|wlan|stp" /sys/fs/pstore/console-ramoops-0 | tail -40
```

What to look for, in order:

| signal in the pstore log | meaning |
|---|---|
| `Linux version 4.19.325-cip124-st8` | the new kernel is what booted. `4.19.127` means the old boot image is still in place |
| `cmd (4),arg(...)` then `built-in mode` | `wmt_loader` reached the driver and sent the init ioctl |
| `built-in self init start` / `done, ret:0` | the 20 s kernel fallback ran (it only matters if the ioctl never arrived) |
| `do wlan module init failed` or firmware errors | the driver is in but the firmware path or the chip handshake is wrong |

If pstore is empty, the ramoops node did not register (or the reboot cleared
it); the only remaining signal is behaviour: does Wi-Fi actually turn on.

Optional, if `/data` is mounted in TWRP: `/data/vendor/connsyslog/` and
`/data/vendor/stp_dump/` are written by the vendor stack when it comes up, so
their contents date the last successful init.

### Where the paths come from

Every path below is in our kernel image and was **not** in the stock kernel,
because on stock it came from a module:

| path | our kernel | stock kernel |
|---|---|---|
| `/dev/wmtdetect` | built in (`module_init`) | from `wmt_drv.ko` |
| `/dev/wmtWifi` | built in | from `wmt_chrdev_wifi.ko` |
| `/dev/stpbt` | built in | from `bt_drv.ko` |
| `/dev/stpgps`, `/dev/gps_emi` | built in | from `gps_drv.ko` |
| `/dev/stpwmt` | built in | from `wmt_drv.ko` |
| `/dev/fm` | built in | from `fmradio_drv.ko` |
| `/proc/driver/wmt_user_proc` | built in | from `wmt_drv.ko` |
| `/proc/driver/bt_dbg` | built in | from `bt_drv.ko` |

`/dev/wmtdetect` exists from kernel init onwards. The rest are created when
connectivity init runs, i.e. after `wmt_loader`'s ioctl or after the 20 s
fallback, so their absence early in the log is expected.

## 9. Rollback

A vendor image change is a separate partition from boot: restoring the stock
`vendor.img` in TWRP returns the vendor side to exactly today's state without
touching boot, recovery or data. The vendor image must be backed up off-device
before the first flash, the same way the boot backup was.
