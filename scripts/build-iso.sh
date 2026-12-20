#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
iso=$(realpath -- "${1:-$HOME/Downloads/debian-live-13.8.0-amd64-xfce.iso}")
make check-build-deps
mkdir -p .build dist
work=$(mktemp -d .build/iso.XXXXXX)
trap 'rm -rf -- "$work"' EXIT
make BUILD_DIR="$work/executive" all
xorriso -osirrox on -indev "$iso" \
    -extract /live/filesystem.squashfs "$work/base.squashfs" \
    -extract /boot/grub/grub.cfg "$work/grub.cfg" \
    -extract /boot/grub/live-theme/theme.txt "$work/theme.txt" \
    -extract /isolinux/menu.cfg "$work/menu.cfg" \
    -extract /isolinux/live.cfg "$work/live.cfg" \
    -extract /md5sum.txt "$work/md5sum.txt"
# This overlay and the installer branding target Debian 13 Trixie.
unsquashfs -cat "$work/base.squashfs" usr/lib/os-release > "$work/base-os-release"
if ! grep -qxE 'ID=debian|ID="debian"' "$work/base-os-release" ||
   ! grep -qxE 'VERSION_ID=13|VERSION_ID="13"' "$work/base-os-release" ||
   ! grep -qxE 'VERSION_CODENAME=trixie|VERSION_CODENAME="trixie"' "$work/base-os-release"; then
    echo "GRiD-OS requires a Debian 13 Trixie Xfce live ISO." >&2
    exit 1
fi
chmod u+w "$work/"*.{cfg,txt}
unsquashfs -no-progress -processors 6 -pf "$work/base.pseudo" "$work/base.squashfs"

stage="$work/stage"
install -Dm755 "$work/executive/grid-executive-gtk3" "$stage/usr/libexec/gridos/grid-executive-gtk3"
install -Dm755 "$work/executive/grid-executive-gtk4" "$stage/usr/libexec/gridos/grid-executive-gtk4"
install -Dm755 "$work/executive/grid-compass-gtk3" "$stage/usr/libexec/gridos/grid-compass-gtk3"
install -Dm755 "$work/executive/grid-compass-gtk4" "$stage/usr/libexec/gridos/grid-compass-gtk4"
desktop=usr/share/desktop-base/ceratopsian-theme
installer=etc/calamares/branding/debian
mkdir -p "$stage/"{"$desktop/grub","$desktop/login","$desktop/wallpaper/contents/images","$installer",etc,usr/lib}
xfce=etc/xdg/xfce4/xfconf/xfce-perchannel-xml
wallpapers=usr/share/backgrounds
mkdir -p "$stage/$xfce" "$stage/$wallpapers/xfce" "$stage/$wallpapers/gridos"
for path in "$installer/branding.desc" "$installer/show.qml" etc/os-release usr/lib/os-release \
    "$xfce/xsettings.xml"; do
    unsquashfs -cat "$work/base.squashfs" "$path" > "$stage/$path"
done
profile=usr/share/desktop-base/profiles/xdg-config/xfce4/xfconf/xfce-perchannel-xml
unsquashfs -cat "$work/base.squashfs" "$profile/xfce4-desktop.xml" > "$stage/$xfce/xfce4-desktop.xml"
sed -i 's|/usr/share/images/desktop-base/default|/usr/share/backgrounds/gridos/GRiD-Wallpaper.png|g' \
    "$stage/$xfce/xfce4-desktop.xml"
sed -i 's/name="ThemeName" type="string" value="Xfce"/name="ThemeName" type="string" value="GRiD-Compass"/' \
    "$stage/$xfce/xsettings.xml"
sed -i -E 's/(name="FontName" type="string" value=")[^"]*/\1Compass 1101 Extended 10/; s/(name="MonospaceFontName" type="string" value=")[^"]*/\1Compass 1101 Extended 10/' "$stage/$xfce/xsettings.xml"
cat > "$stage/$xfce/xfwm4.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<channel name="xfwm4" version="1.0">
  <property name="general" type="empty">
    <property name="theme" type="string" value="GRiD-Compass"/>
  </property>
</channel>
EOF
sed -i -E \
    -e 's/^(PRETTY_NAME|NAME)=.*/\1="GRiD-OS"/' \
    -e '/^ID_LIKE=/d' \
    -e 's/^ID=.*/ID=gridos\nID_LIKE=debian/' \
    "$stage/"{etc,usr/lib}/os-release
sed -i -e 's/Debian GNU\/Linux/GRiD-OS/g' \
    -e 's/Debian 13/GRiD-OS 13/g' -e 's/:    Debian$/:    GRiD-OS/' \
    -e 's/: Debian$/: GRiD-OS/' "$stage/$installer/branding.desc"
project=https://github.com/KyotoBlazeDev/GRiD-OS-Linux
sed -i -E "s|^HOME_URL=.*|HOME_URL=\"$project/tree/main\"|; s|^SUPPORT_URL=.*|SUPPORT_URL=\"$project/issues\"|; s|^BUG_REPORT_URL=.*|BUG_REPORT_URL=\"$project/issues\"|" "$stage/"{etc,usr/lib}/os-release
sed -i -E "s|^(    productUrl:).*|\1 $project/tree/main|; s|^(    supportUrl:).*|\1 $project/issues|; s|^(    knownIssuesUrl:).*|\1 $project/issues|; s|^(    releaseNotesUrl:).*|\1 $project/releases|; /    donateUrl:/d" "$stage/$installer/branding.desc"
sed -i 's/Debian GNU\/Linux/GRiD-OS/g' "$stage/$installer/show.qml"

# Use the original wordmark on a dark background for boot and desktop surfaces.
magick -background none assets/GRiD.svg -resize 540x -channel A -threshold 0 +channel \
    -fill '#efaa51' -colorize 100 "$work/amber.png"
magick -size 1920x1080 xc:'#19140f' "$work/amber.png" -gravity center \
    -compose over -composite "$work/desktop.png"
cp "$work/desktop.png" "$stage/$wallpapers/gridos/GRiD-Wallpaper.png"
magick "$work/desktop.png" "$stage/$wallpapers/xfce/xfce-blue.jpg"
# Keep the firmware menus below the wordmark.
magick -size 640x480 xc:'#19140f' \( "$work/amber.png" -resize 320x \) \
    -gravity north -geometry +0+28 -compose over -composite "$work/bios.png"
magick -size 800x600 xc:'#19140f' \( "$work/amber.png" -resize 420x \) \
    -gravity north -geometry +0+100 -compose over -composite "$work/grub.png"
cp "$work/bios.png" "$stage/$desktop/grub/grub-4x3.png"
cp "$work/grub.png" "$stage/$desktop/grub/grub-16x9.png"
for directory in "$desktop/"{wallpaper,lockscreen}/contents/images "$desktop/login"; do
    mkdir -p "$stage/$directory"
    data=$(base64 -w0 "$work/desktop.png")
    if [[ $directory == */login ]]; then
        names=(background background-nologo)
    else
        names=(1280x1024 1280x800 2520x1080 1920x1200 1920x1080 1080x2160)
    fi
    for name in "${names[@]}"; do
        printf '<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="1920" height="1080" viewBox="0 0 1920 1080"><image width="1920" height="1080" xlink:href="data:image/png;base64,%s"/></svg>\n' \
            "$data" > "$stage/$directory/$name.svg"
    done
done
# Xfdesktop uses this compiled-in fallback for monitors without a saved backdrop.
cp "$stage/$desktop/wallpaper/contents/images/1920x1080.svg" "$stage/$wallpapers/xfce/xfce-x.svg"
for name in debian-logo welcome slide1; do
    cp "$work/amber.png" "$stage/$installer/$name.png"
done

# Keep Plymouth's password and status callbacks from the base theme.
base_theme=usr/share/plymouth/themes/ceratopsian
plymouth_theme=usr/share/plymouth/themes/gridos-amber
mkdir -p "$stage/$plymouth_theme"
for file in password_dot.png password_field.png; do
    unsquashfs -cat "$work/base.squashfs" "$base_theme/$file" > "$stage/$plymouth_theme/$file"
done
unsquashfs -cat "$work/base.squashfs" "$base_theme/ceratopsian.script" | sed \
    -e 's/0.1484, 0.2266, 0.2773/0.098, 0.078, 0.059/g' \
    -e 's|frilldim.logo.x,frilldim.logo.y,-4|(Window.GetWidth() - logo.GetWidth()) / 2,Window.GetHeight() / 3,-4|' \
    > "$stage/$plymouth_theme/gridos-amber.script"
magick "$work/amber.png" -resize 440x "PNG32:$stage/$plymouth_theme/logo.png"
magick -size 1437x1441 xc:none "PNG32:$stage/$plymouth_theme/frill.png"
cp "$stage/$plymouth_theme/frill.png" "$stage/$plymouth_theme/glow.png"

python3 scripts/brand-root.py "$work/base.pseudo" "$stage" "$work/root.pseudo"
mkdir "$work/empty"
mksquashfs "$work/empty" "$work/filesystem.squashfs" -pf "$work/root.pseudo" \
    -noappend -root-mode 755 -root-uid 0 -root-gid 0 -comp zstd -Xcompression-level 6 -processors 6 -no-progress

sed -i -e 's/Live system/GRiD-OS Live/g' -e 's/quiet splash/quiet/g' "$work/"{grub,live}.cfg
sed -i 's/Live Boot Menu with GRUB/GRiD-OS/' "$work/theme.txt"
sed -i 's/Boot menu/GRiD-OS/' "$work/menu.cfg"
# The Calamares installer runs from the live desktop and installs the branded filesystem.
sed -i '/^# Installer (if any)/,/^submenu '\''Utilities/{ /^submenu '\''Utilities/!d; }' "$work/grub.cfg"
sed -i '/^include install.cfg$/d' "$work/menu.cfg"
cp "$stage/usr/share/gridos/CREDITS" "$work/CREDITS"
printf '%s\n' 'GRiD-OS 13 amd64 Live (Debian 13 Trixie Xfce base)' > "$work/info"

declare -a mappings=()
while read -r file target; do
    mappings+=(-map "$work/$file" "/$target")
    sed -i "\|  $target\$|d; \|  ./$target\$|d" "$work/md5sum.txt"
    printf '%s  %s\n' "$(md5sum "$work/$file" | cut -d ' ' -f 1)" "$target" >> "$work/md5sum.txt"
done <<'EOF'
filesystem.squashfs live/filesystem.squashfs
grub.cfg boot/grub/grub.cfg
theme.txt boot/grub/live-theme/theme.txt
grub.png boot/grub/splash.png
menu.cfg isolinux/menu.cfg
live.cfg isolinux/live.cfg
bios.png isolinux/splash.png
info .disk/info
CREDITS GRiD-OS-CREDITS.txt
EOF
xorriso -indev "$iso" -outdev "$work/GRiD-OS.iso" -volid GRID_OS_13_AMD64 \
    "${mappings[@]}" -map "$work/md5sum.txt" /md5sum.txt -boot_image any replay
mv "$work/GRiD-OS.iso" dist/GRiD-OS-13-amd64.iso
(cd dist && sha256sum GRiD-OS-13-amd64.iso > GRiD-OS-13-amd64.iso.sha256)
