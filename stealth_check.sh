#!/system/bin/sh
# stealth_check.sh — verify module is hidden from every surface
echo "== /proc/modules =="
grep -i paradise /proc/modules && echo "LEAK" || echo "clean"

echo "== /sys/module =="
ls /sys/module 2>/dev/null | grep -i paradise && echo "LEAK" || echo "clean"

echo "== /proc/kallsyms =="
grep -i paradise /proc/kallsyms && echo "LEAK" || echo "clean"

echo "== dmesg =="
dmesg 2>/dev/null | grep -iE 'paradise|taint' && echo "LEAK" || echo "clean"

echo "== device node =="
DEV=$(cat /data/local/tmp/.paradise_dev 2>/dev/null)
if [ -n "$DEV" ]; then
  echo "name: $DEV"
  ls -l "/dev/$DEV" 2>/dev/null || echo "node missing"
  stat -c 'mode=%a uid=%u gid=%g size=%s' "/dev/$DEV" 2>/dev/null || true
else
  echo "no devname recorded"
fi
