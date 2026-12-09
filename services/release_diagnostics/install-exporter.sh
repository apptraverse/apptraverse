#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")" && pwd)"
enable=0
if [[ "${1:-}" == --enable ]]; then enable=1
elif [[ $# -gt 0 ]]; then echo 'Usage: install-exporter.sh [--enable]' >&2; exit 2; fi
[[ $(id -u) -eq 0 ]] || { echo 'Run installation as root' >&2; exit 2; }
getent passwd simplenote-service >/dev/null
getent passwd apptraverse-lifecycle >/dev/null
command -v setfacl >/dev/null || { echo 'Install the host acl package first' >&2; exit 2; }
getent group apptraverse-diagnostics >/dev/null || groupadd --system apptraverse-diagnostics
id apptraverse-diagnostics >/dev/null 2>&1 || useradd --system --gid apptraverse-diagnostics --no-create-home --shell /usr/sbin/nologin apptraverse-diagnostics
install -d -m 0755 /opt/apptraverse-release-diagnostics
for file in export_scoped.py run_export.py; do
  install -m 0644 "$root/$file" "/opt/apptraverse-release-diagnostics/$file"
done
install -d -m 2750 -o simplenote-service -g apptraverse-diagnostics /var/lib/apptraverse-diagnostic-attribution
install -d -m 2750 -o apptraverse-diagnostics -g simplenote-service /var/lib/apptraverse-release-diagnostics
install -d -m 0750 -o root -g apptraverse-diagnostics /etc/apptraverse-release-diagnostics
if [[ ! -e /etc/apptraverse-release-diagnostics/export.env ]]; then
  cat > /etc/apptraverse-release-diagnostics/export.env <<'EOF'
COLLECTOR_INDEX=/var/lib/aether-services/index.sqlite3
ENROLLMENTS_DIR=/var/lib/apptraverse-diagnostic-attribution
EXPORT_DIR=/var/lib/apptraverse-release-diagnostics
DETAIL_MAX_ROWS=500
RECEIPT_WINDOW_SECONDS=86400
EOF
  chown root:apptraverse-diagnostics /etc/apptraverse-release-diagnostics/export.env
  chmod 0640 /etc/apptraverse-release-diagnostics/export.env
fi
# Only the isolated helper receives collector index read access. The release
# service receives read-only aggregate/detail exports, never collector membership.
setfacl -m u:apptraverse-diagnostics:--x /var/lib/aether-services
for file in /var/lib/aether-services/index.sqlite3{,-wal,-shm}; do
  if [[ -f "$file" ]]; then setfacl -m u:apptraverse-diagnostics:r-- "$file"; fi
done
install -d -m 0755 /etc/systemd/system/simplenote.service.d
cat > /etc/systemd/system/simplenote.service.d/diagnostics.conf <<'EOF'
[Service]
Environment=SIMPLENOTE_TELEMETRY_ENROLLMENTS_DIR=/var/lib/apptraverse-diagnostic-attribution
Environment=SIMPLENOTE_DIAGNOSTICS_DIR=/var/lib/apptraverse-release-diagnostics
ReadWritePaths=/var/lib/apptraverse-diagnostic-attribution
EOF
for unit in apptraverse-release-diagnostics.service apptraverse-release-diagnostics.timer; do
  install -m 0644 "$root/$unit" "/etc/systemd/system/$unit"
done
systemctl daemon-reload
if [[ $enable -eq 1 ]]; then
  systemctl restart simplenote.service
  systemctl enable --now apptraverse-release-diagnostics.timer
  systemctl start apptraverse-release-diagnostics.service
else
  echo 'Installed without restarting services. After deploying the vetted native service, rerun with --enable.'
fi
