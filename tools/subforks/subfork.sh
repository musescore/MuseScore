#!/usr/bin/env bash
# Point a submodule at either its official repository or a personal fork.
# Repo-root wrappers (./wf-muse, ./wf-docs) select the submodule.

set -euo pipefail

MODULE=""
FORK_URL=""
TASK=""
BRANCH=""

usage() {
    cat <<'EOF'
Usage:
  ./wf-muse <task> [-b <branch>] [-f <fork-url>]
  ./wf-docs <task> [-b <branch>] [-f <fork-url>]

  ./wf-muse use-origin
  ./wf-muse use-fork
  ./wf-muse make-branch -b <branch>

Tasks:
  use-fork      Point the submodule at your fork. Its upstream remote becomes
                the official repository.
  use-origin    Point the submodule at the official repository.
  sync-origin   use-origin, then check out the remote tip of the submodule.
  make-branch   Rebase this repo onto upstream/main, update the submodule to
                its remote tip, switch the submodule to your fork, and create
                the same branch here and in the submodule.

Fork URL is read by the wrapper from a gitignored *.local file and passed as -f:
  ./wf-muse       wf_muse_fork_url.local
  ./wf-docs   wf_docs_fork_url.local
EOF
}

while [[ "$#" -gt 0 ]]; do
    case $1 in
        --module) MODULE="$2"; shift ;;
        -f|--fork) FORK_URL="$2"; shift ;;
        -b|--branch) BRANCH="$2"; shift ;;
        -h|--help) usage; exit 0 ;;
        -*) echo "Unknown parameter passed: $1"; usage; exit 1 ;;
        *)
            if [[ -n "$TASK" ]]; then
                echo "Unknown parameter passed: $1"
                usage
                exit 1
            fi
            TASK="$1"
            ;;
    esac
    shift
done

if [[ -z "$MODULE" ]]; then
    echo "error: not set MODULE"
    usage
    exit 1
fi

case "$MODULE" in
    muse)
        MODULE_PATH="muse"
        MODULE_NAME="muse_framework"
        ORIGIN_URL="https://github.com/musescore/muse_framework.git"
        ;;
    dev-docs)
        MODULE_PATH="dev-docs"
        MODULE_NAME="dev-docs"
        ORIGIN_URL="https://github.com/musescore/dev-docs.git"
        ;;
    *)
        echo "error: unknown submodule '$MODULE' (known: muse, dev-docs)"
        exit 1
        ;;
esac

cd "$(git rev-parse --show-toplevel)"

if [[ -z "$FORK_URL" ]]; then
    echo "error: fork URL is not set (pass -f)"
    exit 1
fi
if [[ -z "$TASK" ]]; then
    echo "error: task is required"
    usage
    exit 1
fi

echo "submodule: $MODULE_PATH"
echo "fork: $FORK_URL"
echo "task: $TASK"

in_module() {
    git -C "$MODULE_PATH" "$@"
}

ensure_submodule() {
    if [[ ! -e "$MODULE_PATH/.git" ]]; then
        git submodule update --init -- "$MODULE_PATH"
    fi
}

drop_upstream() {
    if in_module remote get-url upstream >/dev/null 2>&1; then
        in_module remote remove upstream
    fi
}

# Local checkout only. .gitmodules keeps the committed URL, so switching
# does not show up in git status. `submodule sync` and `set-url` rewrite
# .gitmodules and must not be used here. `init` does not overwrite a URL
# already stored in .git/config.
point_submodule() {
    local url="$1"
    git config "submodule.${MODULE_NAME}.url" "$url"
}

# Fetch URL always follows the switch. An explicit push URL is moved with
# it, so `git push` cannot stay pointed at the previous repository. When
# pushurl is unset, Git pushes to the fetch URL, and that fallback stays.
#
# `submodule update` fetches missing commits through this remote, not through
# the superproject URL. Retarget it before any update. A cached clone keeps
# its git dir after the work tree is gone, and its core.worktree then points
# nowhere, so write the config file directly instead of `git remote`.
set_origin_remote() {
    local url="$1"
    local gitdir pushurl
    local -a pushurls
    if [[ -e "$MODULE_PATH/.git" ]]; then
        gitdir="$(in_module rev-parse --absolute-git-dir)"
    else
        gitdir="$(git rev-parse --absolute-git-dir)/modules/${MODULE_NAME}"
        if [[ ! -f "$gitdir/HEAD" ]]; then
            return 0
        fi
    fi
    git config --file "$gitdir/config" remote.origin.url "$url"
    if ! git config --file "$gitdir/config" --get remote.origin.pushurl >/dev/null 2>&1; then
        return 0
    fi
    pushurls=()
    while IFS= read -r pushurl; do
        pushurls+=("$pushurl")
    done < <(git config --file "$gitdir/config" --get-all remote.origin.pushurl)
    git config --file "$gitdir/config" --unset-all remote.origin.pushurl
    for pushurl in "${pushurls[@]}"; do
        [[ -n "$pushurl" ]] || continue
        git config --file "$gitdir/config" --add remote.origin.pushurl "$url"
    done
}

use_fork() {
    point_submodule "$FORK_URL"
    set_origin_remote "$FORK_URL"
    ensure_submodule
    set_origin_remote "$FORK_URL"
    drop_upstream
    in_module remote add upstream "$ORIGIN_URL"
    in_module remote -v
}

use_origin() {
    point_submodule "$ORIGIN_URL"
    set_origin_remote "$ORIGIN_URL"
    git submodule update --init -- "$MODULE_PATH"
    set_origin_remote "$ORIGIN_URL"
    drop_upstream
    in_module remote -v
}

make_branch() {
    local name="$1"

    if ! git remote get-url upstream >/dev/null 2>&1; then
        echo "error: this repo has no 'upstream' remote; add one before make-branch:"
        echo "  git remote add upstream https://github.com/musescore/MuseScore.git"
        exit 1
    fi

    use_origin

    git checkout main
    git fetch upstream
    git rebase upstream/main
    git submodule update --init --remote -- "$MODULE_PATH"

    use_fork

    git checkout -b "$name"
    in_module checkout -b "$name"
    in_module status
    git status
}

case "$TASK" in
    use-fork)
        use_fork
        ;;
    use-origin)
        use_origin
        ;;
    sync-origin)
        use_origin
        git submodule update --init --remote -- "$MODULE_PATH"
        ;;
    make-branch)
        if [[ -z "$BRANCH" ]]; then
            echo "error: not set BRANCH"
            exit 1
        fi
        make_branch "$BRANCH"
        ;;
    *)
        echo "Unknown task: $TASK"
        usage
        exit 1
        ;;
esac
