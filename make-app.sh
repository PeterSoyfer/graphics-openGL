#!/bin/bash
# make-app.sh - build a signed, ready-to-use macOS app from the sphere source.
#
#   ./make-app.sh                         newest sphere-v*.cpp -> app-build/Sphere.app (universal, ad-hoc signed)
#   ./make-app.sh --zip                   ...and app-build/Sphere-<version>-macOS.zip for sending
#   ./make-app.sh --replace tuman-novogodnyaya-mashup.mp3=~/Music/other.mp3
#                                         bundle another file under the name the code asks for
#   ./make-app.sh --assets ~/themes/winter    take the pictures and music from another folder first
#   ./make-app.sh --identity "Developer ID Application: NAME (TEAMID)" --notarize PROFILE --zip
#                                         sign for distribution, notarize, staple, zip
#   ./make-app.sh --help                  all options
#
# The files the app needs are read from the source itself: every  ASSET_DIR "name"  the compiler sees
# (commented-out code is ignored) is copied into Contents/Resources. Apple's GLUT makes that folder the
# working directory when the app starts, so the code's plain file names work unchanged.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"

# ---- defaults -----------------------------------------------------------------------------------------
SOURCE=""                              # empty: the newest sphere-v*.cpp next to this script
APP_NAME="Sphere"
BUNDLE_ID="com.example.sphere"         # placeholder, to be replaced later
VERSION=""                             # empty: taken from the source name (sphere-v4.6.cpp -> 4.6)
ASSETS_DIR=""                          # optional folder searched first for pictures and music
REPLACES=()                            # NAME=FILE pairs
ICON_SOURCE="grob-tex-1024-inv-sph.jpg"
MIN_MACOS="12.0"                       # the oldest macOS the macOS 27.2 SDK can target
ARCHS="arm64 x86_64"                   # universal: Apple silicon and Intel
IDENTITY="-"                           # "-" = ad-hoc signature
NOTARY_PROFILE=""
MAKE_ZIP=0
OUT_DIR="$HERE/app-build"
OPEN_APP=0

usage() {
	cat <<'EOF'
Usage: ./make-app.sh [options]

  --source FILE         source file to build (default: the newest sphere-v*.cpp next to this script)
  --name NAME           app name (default: Sphere)
  --bundle-id ID        bundle identifier (default: com.example.sphere, a placeholder)
  --version X.Y         app version (default: from the source name, e.g. sphere-v4.6.cpp -> 4.6)
  --assets DIR          look for the pictures and music in DIR first, then next to this script
  --replace NAME=FILE   bundle FILE under NAME, one of the file names the code asks for (repeatable)
  --icon IMAGE          picture for the app icon; its square centre crop is used
                        (default: grob-tex-1024-inv-sph.jpg)
  --min-macos X.Y       oldest macOS to support (default: 12.0)
  --arch "LIST"         processor types (default: "arm64 x86_64", i.e. universal)
  --identity NAME       signing identity (default: "-", an ad-hoc signature). For other Macs without
                        warnings: "Developer ID Application: NAME (TEAMID)" plus --notarize
  --notarize PROFILE    notarize with this notarytool keychain profile and staple the ticket
                        (create it once: xcrun notarytool store-credentials PROFILE)
  --zip                 also make <name>-<version>-macOS.zip next to the app
  --out DIR             output folder (default: app-build next to this script)
  --open                open the app when it is done
  -h, --help            this text
EOF
}

die()  { printf '\nmake-app: %s\n' "$*" >&2; exit 1; }
step() { printf '\n== %s\n' "$*"; }
note() { printf '   %s\n' "$*"; }

# ---- options ------------------------------------------------------------------------------------------
while [ $# -gt 0 ]; do
	case "$1" in
		--source)     SOURCE="${2:?--source needs a file}"; shift 2 ;;
		--name)       APP_NAME="${2:?--name needs a value}"; shift 2 ;;
		--bundle-id)  BUNDLE_ID="${2:?--bundle-id needs a value}"; shift 2 ;;
		--version)    VERSION="${2:?--version needs a value}"; shift 2 ;;
		--assets)     ASSETS_DIR="${2:?--assets needs a folder}"; shift 2 ;;
		--replace)    REPLACES+=("${2:?--replace needs NAME=FILE}"); shift 2 ;;
		--icon)       ICON_SOURCE="${2:?--icon needs an image}"; shift 2 ;;
		--min-macos)  MIN_MACOS="${2:?--min-macos needs a version}"; shift 2 ;;
		--arch)       ARCHS="${2:?--arch needs a list}"; shift 2 ;;
		--identity)   IDENTITY="${2:?--identity needs a name}"; shift 2 ;;
		--notarize)   NOTARY_PROFILE="${2:?--notarize needs a profile name}"; shift 2 ;;
		--zip)        MAKE_ZIP=1; shift ;;
		--out)        OUT_DIR="${2:?--out needs a folder}"; shift 2 ;;
		--open)       OPEN_APP=1; shift ;;
		-h|--help)    usage; exit 0 ;;
		*)            usage; die "unknown option: $1" ;;
	esac
done

# ---- 1. tools and inputs ------------------------------------------------------------------------------
step "1. Checking tools and inputs"
for tool in clang clang++ lipo vtool sips iconutil codesign ditto plutil xattr file; do
	command -v "$tool" >/dev/null || die "'$tool' not found. Install the Command Line Tools: xcode-select --install"
done
if [ -z "$SOURCE" ]; then
	SOURCE="$(ls "$HERE"/sphere-v*.cpp 2>/dev/null | sort -V | tail -1 || true)"
	[ -n "$SOURCE" ] || die "no sphere-v*.cpp next to this script; pass --source FILE"
fi
[ -f "$SOURCE" ] || die "source not found: $SOURCE"
SOURCE="$(cd "$(dirname "$SOURCE")" && pwd)/$(basename "$SOURCE")"
SRC_DIR="$(dirname "$SOURCE")"
for f in miniaudio.c miniaudio.h stb_image.h; do
	[ -f "$SRC_DIR/$f" ] || die "$f not found next to the source ($SRC_DIR)"
done
if [ -z "$VERSION" ]; then
	VERSION="$(basename "$SOURCE" | sed -n 's/.*-v\{0,1\}\([0-9][0-9.]*\)\.cpp$/\1/p')"
	[ -n "$VERSION" ] || VERSION="1.0"
fi
if [ -n "$ASSETS_DIR" ]; then
	[ -d "$ASSETS_DIR" ] || die "--assets folder not found: $ASSETS_DIR"
	ASSETS_DIR="$(cd "$ASSETS_DIR" && pwd)"
fi
if [ -n "$NOTARY_PROFILE" ] && [ "$IDENTITY" = "-" ]; then
	die "--notarize needs a Developer ID signature: add --identity \"Developer ID Application: NAME (TEAMID)\""
fi
ARCH_FLAGS=(); for a in $ARCHS; do ARCH_FLAGS+=(-arch "$a"); done
note "source:   $SOURCE"
note "app:      $APP_NAME $VERSION ($BUNDLE_ID), macOS $MIN_MACOS+, $ARCHS"

# ---- 2. the files the code asks for -------------------------------------------------------------------
step "2. Finding the pictures and music the code uses"
# Preprocess with a marker for ASSET_DIR: every file name the compiler sees follows the marker.
ASSETS=()
while IFS= read -r name; do ASSETS+=("$name"); done < <(
	clang++ -std=c++11 -E -DGL_SILENCE_DEPRECATION '-DASSET_DIR="@@ASSET_DIR@@/"' -I"$SRC_DIR" "$SOURCE" 2>/dev/null \
		| grep -o '"@@ASSET_DIR@@/" *"[^"]*"' | sed 's/^"@@ASSET_DIR@@\/" *"\(.*\)"$/\1/' | sort -u)
[ ${#ASSETS[@]} -gt 0 ] || die "found no ASSET_DIR \"...\" file names in $SOURCE"

lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }
expected_kind() {                      # by the name the code uses
	case "$(lower "${1##*.}")" in
		jpg|jpeg|png|gif|bmp|tga|psd|ppm|pgm|pnm|hdr|pic) echo image ;;
		mp3|wav|flac) echo audio ;;
		*) echo other ;;
	esac
}
actual_kind() {                        # by the file's content
	case "$(file -b "$1")" in
		*JPEG*|*PNG*|*GIF*|*"PC bitmap"*|*Targa*|*Photoshop*|*Netpbm*|*"Radiance"*) echo image ;;
		*"MPEG ADTS, layer III"*|*"Audio file with ID3"*|*"WAVE audio"*|*"FLAC audio"*) echo audio ;;
		*) echo other ;;
	esac
}
replacement_for() {                    # prints FILE for NAME if --replace NAME=FILE was given
	local pair
	for pair in ${REPLACES[@]+"${REPLACES[@]}"}; do
		if [ "${pair%%=*}" = "$1" ]; then printf '%s' "${pair#*=}"; return 0; fi
	done
	return 1
}
for pair in ${REPLACES[@]+"${REPLACES[@]}"}; do    # every --replace must name a file the code asks for
	case "$pair" in *=*) ;; *) die "--replace needs NAME=FILE, got: $pair" ;; esac
	known=0; for name in "${ASSETS[@]}"; do [ "$name" = "${pair%%=*}" ] && known=1; done
	[ $known -eq 1 ] || die "--replace ${pair%%=*}: the code does not ask for that name. It asks for: ${ASSETS[*]}"
done

ASSET_FILES=()                         # where each asset comes from, same order as ASSETS
for name in "${ASSETS[@]}"; do
	src=""; how=""
	if src="$(replacement_for "$name")"; then
		how="replaced"; src="${src/#\~/$HOME}"
	elif [ -n "$ASSETS_DIR" ] && [ -f "$ASSETS_DIR/$name" ]; then
		src="$ASSETS_DIR/$name"; how="from --assets"
	else
		src="$HERE/$name"; how="default"
	fi
	[ -f "$src" ] || die "$name not found (looked for $src)"
	want="$(expected_kind "$name")"; got="$(actual_kind "$src")"
	if [ "$want" = image ] && [ "$got" != image ]; then
		case "$(file -b "$src")" in
			*image*|*Image*|*TIFF*) hint="Convert it first, e.g.: sips -s format png \"$src\" --out new.png" ;;
			*) hint="Choose a picture file instead." ;;
		esac
		die "$name: $src is not a picture the program can read ($(file -b "$src" | cut -c1-60)).
   It reads JPEG, PNG, GIF, BMP, TGA, PSD, PPM/PGM, HDR. $hint"
	fi
	if [ "$want" = audio ] && [ "$got" != audio ]; then
		case "$(file -b "$src")" in
			*audio*|*Audio*|*Ogg*|*AIFF*|*"ISO Media"*) hint="Convert it first, e.g.: afconvert -f WAVE -d LEI16 \"$src\" new.wav" ;;
			*) hint="Choose a music file instead." ;;
		esac
		die "$name: $src is not audio the program can play ($(file -b "$src" | cut -c1-60)).
   It plays MP3, WAV and FLAC. $hint"
	fi
	if [ "$want" = audio ]; then       # the code's name and the content should be the same kind of audio
		ext="$(lower "${name##*.}")"; d="$(file -b "$src")"
		case "$ext:$d" in
			mp3:*"layer III"*|mp3:*ID3*|wav:*WAVE*|flac:*FLAC*) ;;
			*) note "warning: $name will hold $(printf '%s' "$d" | cut -c1-40); safer to give it a matching name in the code" ;;
		esac
	fi
	ASSET_FILES+=("$src")
	note "$(printf '%-32s <- %s (%s)' "$name" "$src" "$how")"
done

ICON_FILE="${ICON_SOURCE/#\~/$HOME}"
if [ ! -f "$ICON_FILE" ]; then
	if [ -n "$ASSETS_DIR" ] && [ -f "$ASSETS_DIR/$ICON_SOURCE" ]; then ICON_FILE="$ASSETS_DIR/$ICON_SOURCE"
	elif [ -f "$HERE/$ICON_SOURCE" ]; then ICON_FILE="$HERE/$ICON_SOURCE"
	else die "icon picture not found: $ICON_SOURCE"; fi
fi
[ "$(actual_kind "$ICON_FILE")" = image ] || die "icon: $ICON_FILE is not a picture sips can crop"

# ---- 3. output folder ---------------------------------------------------------------------------------
step "3. Preparing $OUT_DIR"
MARKER=".made-by-make-app"
if [ -e "$OUT_DIR" ] && [ ! -e "$OUT_DIR/$MARKER" ] && [ -n "$(ls -A "$OUT_DIR" 2>/dev/null)" ]; then
	die "$OUT_DIR exists and was not made by this script; choose another one with --out"
fi
mkdir -p "$OUT_DIR"; touch "$OUT_DIR/$MARKER"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
BUILD="$OUT_DIR/build"; APP="$OUT_DIR/$APP_NAME.app"
rm -rf "$BUILD" "$APP"; mkdir -p "$BUILD"

# ---- 4. compile ---------------------------------------------------------------------------------------
step "4. Compiling ($ARCHS, macOS $MIN_MACOS+)"
clang -O2 -mmacosx-version-min="$MIN_MACOS" "${ARCH_FLAGS[@]}" -c "$SRC_DIR/miniaudio.c" -o "$BUILD/miniaudio.o" \
	2> "$BUILD/miniaudio.log" || { cat "$BUILD/miniaudio.log"; die "miniaudio.c did not compile"; }
note "miniaudio.c: compiled"
clang++ -std=c++11 -O2 -DGL_SILENCE_DEPRECATION -mmacosx-version-min="$MIN_MACOS" "${ARCH_FLAGS[@]}" -I"$SRC_DIR" \
	"$SOURCE" "$BUILD/miniaudio.o" -framework OpenGL -framework GLUT -o "$BUILD/$APP_NAME" \
	2> "$BUILD/compile.log" || { cat "$BUILD/compile.log"; die "$(basename "$SOURCE") did not compile"; }
WARNINGS=$(grep ': warning:' "$BUILD/compile.log" | sort -u | wc -l | tr -d ' ' || true)   # each appears once per processor type
note "$(basename "$SOURCE"): compiled ($WARNINGS warnings, see build/compile.log)"

# ---- 5. bundle ----------------------------------------------------------------------------------------
step "5. Assembling $APP_NAME.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$BUILD/$APP_NAME" "$APP/Contents/MacOS/$APP_NAME"
i=0
for name in "${ASSETS[@]}"; do
	cp "${ASSET_FILES[$i]}" "$APP/Contents/Resources/$name"; i=$((i + 1))
done
note "${#ASSETS[@]} files copied into Contents/Resources"

# icon: square centre crop -> every size Finder and the Dock use -> AppIcon.icns
side=$(sips -g pixelWidth -g pixelHeight "$ICON_FILE" | awk '/pixel/ {print $2}' | sort -n | head -1)
ICONSET="$BUILD/AppIcon.iconset"; mkdir -p "$ICONSET"
sips -s format png -c "$side" "$side" "$ICON_FILE" --out "$BUILD/icon-square.png" >/dev/null
for s in 16 32 128 256 512; do
	sips -s format png -z $s $s "$BUILD/icon-square.png" --out "$ICONSET/icon_${s}x${s}.png" >/dev/null
	sips -s format png -z $((2 * s)) $((2 * s)) "$BUILD/icon-square.png" --out "$ICONSET/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns"
note "icon: centre ${side}x${side} of $(basename "$ICON_FILE")"

cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key>            <string>$APP_NAME</string>
	<key>CFBundleIdentifier</key>            <string>$BUNDLE_ID</string>
	<key>CFBundleName</key>                  <string>$APP_NAME</string>
	<key>CFBundlePackageType</key>           <string>APPL</string>
	<key>CFBundleShortVersionString</key>    <string>$VERSION</string>
	<key>CFBundleVersion</key>               <string>$VERSION</string>
	<key>CFBundleIconFile</key>              <string>AppIcon</string>
	<key>CFBundleInfoDictionaryVersion</key> <string>6.0</string>
	<key>LSMinimumSystemVersion</key>        <string>$MIN_MACOS</string>
	<key>LSApplicationCategoryType</key>     <string>public.app-category.entertainment</string>
</dict>
</plist>
EOF
plutil -lint "$APP/Contents/Info.plist" >/dev/null || die "Info.plist is not valid"
note "Info.plist: $BUNDLE_ID, version $VERSION, macOS $MIN_MACOS+"

# ---- 6. sign ------------------------------------------------------------------------------------------
step "6. Signing"
xattr -cr "$APP" 2>/dev/null || true         # no Finder/quarantine metadata inside a signed bundle
if [ "$IDENTITY" = "-" ]; then
	codesign --force --options runtime --timestamp=none --sign - "$APP" 2> "$BUILD/codesign.log" \
		|| { cat "$BUILD/codesign.log"; die "ad-hoc signing failed"; }
	note "ad-hoc signature, hardened runtime (runs here; other Macs ask once, see the notes at the end)"
else
	codesign --force --options runtime --timestamp --sign "$IDENTITY" "$APP" 2> "$BUILD/codesign.log" \
		|| { cat "$BUILD/codesign.log"; die "codesign failed with identity: $IDENTITY"; }
	note "signed by: $IDENTITY (hardened runtime, secure timestamp)"
fi
codesign --verify --deep --strict "$APP" || die "the signature does not verify"
note "signature verified"

# ---- 7. notarize (optional) ---------------------------------------------------------------------------
if [ -n "$NOTARY_PROFILE" ]; then
	step "7. Notarizing with profile '$NOTARY_PROFILE' (this uploads the app to Apple and waits)"
	ditto -c -k --keepParent "$APP" "$BUILD/notarize.zip"
	xcrun notarytool submit "$BUILD/notarize.zip" --keychain-profile "$NOTARY_PROFILE" --wait || die "notarization failed"
	xcrun stapler staple "$APP" || die "stapling failed"
	note "notarized and stapled"
fi

# ---- 8. zip (optional) and report ---------------------------------------------------------------------
ZIP=""
if [ $MAKE_ZIP -eq 1 ]; then
	ZIP="$OUT_DIR/$APP_NAME-$VERSION-macOS.zip"; rm -f "$ZIP"
	ditto -c -k --norsrc --noextattr --keepParent "$APP" "$ZIP"
fi

step "Done"
BIN="$APP/Contents/MacOS/$APP_NAME"
note "app:        $APP ($(du -sh "$APP" | cut -f1))"
note "processors: $(lipo -archs "$BIN"); oldest macOS: $(vtool -show-build "$BIN" | awk '/minos/ {print $2; exit}')"
note "libraries:  $(otool -L "$BIN" | awk '/^\t/ {print $1}' | sort -u | sed 's#.*/##' | tr '\n' ' ')"
[ -n "$ZIP" ] && note "zip:        $ZIP ($(du -h "$ZIP" | cut -f1))"
VERDICT="$(spctl --assess --type execute "$APP" 2>&1 | head -1 || true)"
note "Gatekeeper: ${VERDICT:-accepted}"
if [ "$IDENTITY" = "-" ]; then
	note "On another Mac, a downloaded copy opens after System Settings > Privacy & Security > Open Anyway"
	note "(or: xattr -dr com.apple.quarantine /Applications/$APP_NAME.app). Use --identity and --notarize to avoid that."
fi
[ $OPEN_APP -eq 1 ] && open -n "$APP"
exit 0
