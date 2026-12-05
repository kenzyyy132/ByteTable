# Git and GitHub Workflow (3 members)

## One-time setup (each member, inside WSL Ubuntu)
```bash
git config --global user.name  "Your Real Name"
git config --global user.email "the-email-of-your-github-account"
git config --global init.defaultBranch main
ssh-keygen -t ed25519 -C "your-github-email"      # press Enter for defaults
cat ~/.ssh/id_ed25519.pub                          # copy → GitHub → Settings → SSH and GPG keys → New SSH key
ssh -T git@github.com                              # expect: "Hi <username>! You've successfully authenticated"
```
Your commits are credited to the GitHub account whose email matches `user.email`.

## Creating the GitHub repository (one member, after approval)
1. GitHub → New repository → name `bytetable`, **Private** (until the instructor asks otherwise),
   **no** README/.gitignore/license (we already have them).
2. Settings → Collaborators → invite the other two members.
3. In `~/bytetable`: `git remote add origin git@github.com:<owner>/bytetable.git`
   then `git push -u origin main` (only after the first approved commit).

## Daily flow (feature branch → pull request → review → merge)
```bash
git switch main && git pull                 # start from the latest main
git switch -c feat/schema                   # one branch per checkpoint
# ... edit, make, make test, make sanitize ...
git status && git diff                      # review what changed
git add src/schema.c src/schema.h tests/test_schema.c docs/PROGRESS.md
git commit -m "schema: parse and validate column definitions"
git push -u origin feat/schema              # then open a Pull Request on GitHub
```
- Another member reviews the PR (reads code, runs `make test`), then merges with
  **"Create a merge commit"** (keeps each person's individual commits; do not squash).
- After merge: `git switch main && git pull && git branch -d feat/schema`.

## Rules
- Commit only code that builds and whose tests pass; never commit `build/`.
- Small commits with clear messages: `area: what changed` (e.g. `csv: handle CRLF line endings`).
- Each member commits their own work from their own account. No fake authors, no backdated commits.
- Conflicts: stop, read both versions, resolve together, rebuild and retest before committing.
- Never commit secrets, `.claude/settings.local.json`, or personal files.
