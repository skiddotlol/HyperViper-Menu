#!/system/bin/sh
{
    here=$(cd "$(dirname "$0")" && pwd)
    downloads=${DOWNLOADS:-/sdcard/Download}
    zip=$(ls -t "$downloads"/HyperViper-Menu*.zip 2>/dev/null | head -n 1)
    if [ -n "$zip" ]; then
        echo "Installing $zip"
        unzip -o -q -d "$here" "$zip" || { echo "STOP: that zip is broken, so nothing was deleted. Download it again"; exit 1; }
        rm -f "$downloads"/HyperViper-Menu*.zip
    else
        echo "No new zip in Downloads, so loading the version you have"
    fi
    exec sh "$here/run.sh"
}
