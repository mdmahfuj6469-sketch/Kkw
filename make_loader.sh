#!/bin/bash
# make_loader.sh — embed driver.ko into a one-click self-extracting .sh loader
set -e
KO="${1:-driver.ko}"
OUT="${2:-loader.sh}"
BANNER="Loaded successfully"
[ -f "$KO" ] || { echo "missing $KO"; exit 1; }
B64=$(base64 -w0 "$KO")

cat > "$OUT" <<EOF
#!/system/bin/sh
# self-extracting paradise loader
set -e
TMP=/data/local/tmp/.p_\$\$
base64 -d > "\$TMP" <<'B64'
$B64
B64
chmod 600 "\$TMP"

# pick a random 6-char [a-z0-9] device name and hand it to the module
DEVNAME=\$(cat /dev/urandom | tr -dc 'a-z0-9' | head -c6)
insmod "\$TMP" devname="\$DEVNAME" || { rm -f "\$TMP"; exit 1; }
rm -f "\$TMP"

# scrub the load-time taint line from the ring buffer
dmesg -C >/dev/null 2>&1 || true

# record the node name for the checker
echo "\$DEVNAME" > /data/local/tmp/.paradise_dev
echo "$BANNER"
EOF
chmod +x "$OUT"
echo "wrote $OUT"
