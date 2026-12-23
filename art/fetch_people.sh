#!/usr/bin/env bash
# Downloads what people.py and textures.py start from: MakeHuman's people and clothes (270 MB) and three Poly Haven skies, all CC0.
cd "$(dirname "$0")" && set -e
LIST="$PWD/makehuman_files.txt"; mkdir -p ../assets_src && cd ../assets_src
mkdir -p mh_repo mh_zip mh sky
(cd mh_repo && xargs -P 8 -I{} curl -sfL --retry 3 --create-dirs -o {} https://raw.githubusercontent.com/makehumancommunity/makehuman/master/{} < "$LIST")
[ -s mh_zip/system.zip ] || curl -fL --progress-bar --retry 3 -o mh_zip/system.zip https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip
unzip -qo mh_zip/system.zip 'skins/*' 'clothes/*' 'hair/*' 'proxymeshes/*' 'eyebrows/*' 'eyes/*' -d mh
for h in kloofendal_48d_partly_cloudy_puresky belfast_sunset_puresky qwantani_night_puresky; do
  [ -s sky/$h.hdr ] || curl -sfL --retry 3 -o sky/$h.hdr https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/${h}_2k.hdr
done
du -sh .
