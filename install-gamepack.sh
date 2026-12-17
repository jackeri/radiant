#!/bin/sh

# installs a game pack
# Usage:
#   install-gamepack.sh gamepack installdir

set -ex

: ${CP:=cp}
: ${CP_R:=cp -r}

pack=$1
dest=$2

# Some per-game workaround for malformed gamepack
case $pack in
	*/JediAcademyPack)
		pack="$pack/Tools"
	;;
	*/PreyPack|*/Quake3Pack)
		pack="$pack/tools"
	;;
	*/WolfPack)
		pack="$pack/bin"
	;;
	*/SmokinGunsPack|*/UnvanquishedPack)
		pack="$pack/build/netradiant"
	;;
	*/WoPPack)
		pack="$pack/netradiant"
	;;
esac

for GAMEFILE in "$pack/games"/*.game; do
	if [ x"$GAMEFILE" != x"$pack/games/*.game" ]; then
		$CP "$GAMEFILE" "$dest/games/"
	fi
done

# What the game pack does not know: the editor's extensions (contrib/etscript), and the ground of painted terrain
case $pack in
	*/ETPack)
		if ! grep -q 'extensions=' "$pack/games/et.game"; then
			sed 's/type="et"/type="et" extensions="etscript" terrain_steps="grasssteps gravelsteps snowsteps woodsteps metalsteps carpetsteps roofsteps" terrain_flags="landmine"/' "$pack/games/et.game" > "$dest/games/et.game"
		fi
	;;
esac
for GAMEDIR in "$pack"/*.game; do
	if [ x"$GAMEDIR" != x"$pack/*.game" ]; then
		$CP_R "$GAMEDIR" "$dest/"
	fi
done

# The link to the Level Designers Reference leads to a site that is gone: open the copy in the game pack instead.
# Edition 1.10, with more on scripts and sample maps, is taken if someone has put it there.
case $pack in
	*/ETPack)
		for PAGE in "docs/LDR-1.10-offline/default.htm" "docs/Level Designers Reference/index.html"; do
			if [ -f "$pack/$PAGE" ] && [ -f "$pack/et.game/game.xlink" ]; then
				mkdir -p "$dest/et.game/docs"
				$CP_R "$pack/${PAGE%/*}" "$dest/et.game/docs/"
				sed "s|url=\"http://www.planetquake.com/simland/[^\"]*\"|url=\"$PAGE\"|" "$pack/et.game/game.xlink" > "$dest/et.game/game.xlink"
				break
			fi
		done
	;;
esac
