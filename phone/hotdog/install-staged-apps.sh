# Runs once at boot (overlay selftest job, root): install iOS 26's staged stock apps the way that
# worked on the earlier port (HANDOFF 2026-10-21): apps into /Applications (root:wheel), their
# placeholders removed, the LaunchServices database deleted and rebuilt by the LaunchServices
# migrator, then SpringBoard restarted so the home screen picks them up.
exec >/dev/console 2>&1
T=/private/var/local/bin/toybox
B=/private/var/local/bin
M=/private/var/local/apps-installed
echo "STAGEDAPPS start: $($T date)"
[ -e $M ] && { echo "already done"; exit 0; }
$T sleep 45
n=0
for a in /private/var/staged_system_apps/*.app; do
	[ -d "$a" ] || continue
	app=${a##*/}
	if [ ! -e "/Applications/$app" ]; then
		$T mv "$a" /Applications/ && n=$((n + 1)) && echo "moved $app"
	fi
	$T chown -R 0:0 "/Applications/$app"
	$T rm -rf "/System/Library/AppPlaceholders/$app"
done
echo "STAGEDAPPS moved $n apps"
$T find /private/var -name 'com.apple.LaunchServices-*.csstore' -print -exec $T rm -f {} \;
$B/runmigrator /System/Library/DataClassMigrators/00LaunchServicesMigrator.migrator
echo "STAGEDAPPS runmigrator rc=$?"
$T touch $M
$T sleep 5
$B/psx -k SpringBoard
echo "STAGEDAPPS done: $($T date)"
