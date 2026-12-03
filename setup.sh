#!/usr/bin/env bash
# Usage : bash setup.sh <felana|hobi|rapa|traz>
# À lancer UNE FOIS après le clone. Configure le garde-fou et prépare ton dossier.
set -e

me="$1"
case "$me" in
  felana|hobi|rapa|traz) ;;
  *) echo "Usage : bash setup.sh <felana|hobi|rapa|traz>"; exit 1 ;;
esac

git config core.hooksPath .githooks
git config odc.folder "$me"
chmod +x .githooks/pre-commit

mkdir -p "$me/versions"
[ -f "$me/NOTES.md" ] || printf '# Notes de %s\n\n- Idées / stratégie / ce qui marche ou pas\n' "$me" > "$me/NOTES.md"
[ -f "$me/LOG.md" ] || printf '| Heure | Version | Changement | Rang / Score |\n|-------|---------|------------|--------------|\n' > "$me/LOG.md"

echo "✅ Prêt. Tu travailles dans '$me/' — et seulement là."
