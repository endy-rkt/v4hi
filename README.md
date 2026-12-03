# ODC Champions 2026 — Qualifications Nationales (Bot Programming)

Repo d'équipe pour la phase **Qualifications Nationales « Bot Programming »** (3 décembre 2026) sur CodinGame.

## Les 3 règles (et il n'y en a pas d'autre)

1. **Chacun travaille uniquement dans son dossier** (`felana/`, `hobi/`, `rapa/`, `traz/`). On peut *lire* les dossiers des autres, jamais les modifier.
2. **Personne n'attend personne.** Aucune validation, aucune review, aucune approbation. Tu avances à ton rythme et tu pushes directement sur `main`.
3. **Le repo reste PRIVÉ.** Le règlement interdit le partage de code entre équipes.

---

## 1. Structure

```
.
├── README.md
├── felana/   (LOG.md, NOTES.md)
├── hobi/     (LOG.md, NOTES.md)
├── rapa/     (LOG.md, NOTES.md)
└── traz/     (LOG.md, NOTES.md)
```

Dans ton dossier, tu fais ce que tu veux. Suggestion (rien d'obligatoire) :

- `bot.<ext>` : ta version actuelle (un seul fichier : l'IDE CodinGame n'en accepte qu'un)
- `NOTES.md` : tes idées, ce qui marche / ne marche pas
- `LOG.md` : heure, version, changement, rang obtenu
- `versions/` : anciennes versions (`bot_v1`, `bot_v2`, ...)

## 2. Workflow

1. Tu développes et tu testes dans ton dossier / dans l'IDE.
2. Tu **soumets sur la plateforme ODC/CodinGame quand tu veux**, sans demander à personne.
3. Tu copies le code soumis dans ton dossier et tu notes le rang dans `LOG.md`.
4. Tu pushes **uniquement ton dossier** :

```bash
git add <ton-dossier>/
git commit -m "rapa: v3 - évitement de collision (rang #210)"
git pull --rebase --autostash
git push
```

5. **Pour t'inspirer des autres** : `git pull`, tu lis leurs dossiers, puis tu **copies/adaptes leurs idées dans TON dossier**. Jamais l'inverse.

Si le push est refusé (quelqu'un a pushé juste avant) : refaire `git pull --rebase --autostash` puis `git push`. Aucun conflit possible tant que chacun reste dans son dossier.

> Utilise `git add <ton-dossier>/` et jamais `git add -A` ou `git add .`, pour ne pas embarquer par erreur autre chose que ton dossier.

## 3. À propos des soumissions (information, pas une règle)

Le règlement précise qu'**une nouvelle soumission écrase la précédente** pour toute l'équipe. Il n'y a **pas de permission à demander** : tu soumets quand tu veux.

Le filet de sécurité est le repo lui-même, pas une validation :
- Chaque version soumise est dans le dossier de son auteur avec son rang dans `LOG.md` : un `git pull` suffit pour voir la meilleure version actuelle.
- Si le classement de l'équipe baisse, **n'importe qui** peut recopier la meilleure version depuis GitHub dans l'IDE et la resoumettre, sans attendre l'accord de quiconque.
- Optionnel : une ligne dans le chat après une soumission (« rapa v3 soumise, rang #210 »). Pas de réponse attendue.

## 4. Rappel du règlement (Qualifications Nationales)

| Point | Détail |
|-------|--------|
| Date | 03/12/2026 |
| Session active | 09h00 → 16h00 **(GMT+1)** = **11h00 → 18h00 heure de Madagascar (GMT+3)** |
| Durée par équipe | Jusqu'à **7 heures** à partir de la connexion, une connexion tardive ne prolonge pas l'épreuve |
| Lien de connexion | 08h00 (GMT+1) = 10h00 heure locale |
| Résultats | 17h00 (GMT+1) = 19h00 heure locale, chaîne YouTube d'Orange Digital Center MEA |
| Qualification | **1 seule équipe par pays** passe aux quarts de finale |
| Score | TrueSkill : forte variation à la soumission, puis min. 100 comparaisons contre les autres joueurs ; re-calcul après la clôture |
| Lieu | Depuis l'université ou dans les locaux ODC / ODC Club (recommandé) |

**IA / LLM** : autorisés. Une API permet de soumettre du code et de récupérer les résultats, y compris via un LLM agentique (bouton **Agent** au-dessus de l'IDE). 🔐 Ne commite jamais de token ou de clé d'API.

**Interdit** : tout partage de code avec d'autres équipes (repo privé, pas de captures de code envoyées à l'extérieur).

## 5. Checklist jour J (chacun pour soi)

- [ ] Compte CodinGame créé et rattaché à l'équipe
- [ ] Repo cloné, premier push de ton dossier OK
- [ ] Lien de connexion reçu (mail de J-1 + lien de 08h00 GMT+1)
- [ ] Un premier bot basique soumis tôt pour avoir un score de départ

Bonne chance à tous 🚀
