#!/usr/bin/env bash
# build-for-termux.sh — 最小化 Termux 引导脚本
#
# 通过聊天/粘贴发送到 Termux 后可直接运行：
#   bash build-for-termux.sh
#
# 本脚本只做：检查并安装构建依赖、克隆或复用 florrio-world 仓库、
# 更新已存在的仓库、然后执行仓库内的完整构建脚本（build-for-termux.sh）。
#
# 可选环境变量:
#   FLORRIO_REPO_URL  覆盖仓库 URL（默认官方仓库）

set -euo pipefail

DEFAULT_REPO_URL="https://github.com/xcx0902/florrio-world.git"
REPO_URL="${FLORRIO_REPO_URL:-$DEFAULT_REPO_URL}"
REPO_NAME="florrio-world"

SCRIPT_PATH="${BASH_SOURCE[0]}"
SCRIPT_DIR="$(cd "$(dirname "$SCRIPT_PATH")" && pwd)"
SCRIPT_ABS="$SCRIPT_DIR/$(basename "$SCRIPT_PATH")"

log() { printf '[bootstrap] %s\n' "$*"; }
warn() { printf '[bootstrap] 警告: %s\n' "$*" >&2; }
die() { printf '[bootstrap] 错误: %s\n' "$*" >&2; exit 1; }

case "$REPO_URL" in
  -*) die "非法仓库 URL: $REPO_URL" ;;
  https://*|http://*|git://*|ssh://*|git@*|/*|./*|../*) ;;
  *) die "不支持的仓库 URL 协议: $REPO_URL" ;;
esac

if [ "$REPO_URL" != "$DEFAULT_REPO_URL" ]; then
  warn "使用非官方仓库 URL: $REPO_URL"
fi

check_symlink_dir() {
  local dir="$1"
  local tmp
  tmp="$(mktemp -d "${dir%/}/.florrio-symlink-test.XXXXXX" 2>/dev/null || true)"
  if [ -z "$tmp" ]; then
    die "无法在 '$dir' 创建临时目录，文件系统可能不支持符号链接"
  fi
  local ok=0
  if ln -s -- "$tmp" "$tmp/link" 2>/dev/null; then
    ok=1
  fi
  rm -rf -- "$tmp"
  if [ "$ok" != 1 ]; then
    die "目录 '$dir' 所在文件系统不支持符号链接，请移动到 Termux 私有目录（如 ~）后重试"
  fi
}

if [ -z "${PREFIX:-}" ] || [ ! -d "${PREFIX:-}" ]; then
  die "此脚本仅用于 Termux (Android)。"
fi
command -v pkg >/dev/null 2>&1 || die "未找到 pkg 命令，请在 Termux 中运行"

need=()
command -v git >/dev/null 2>&1 || need+=(git)
command -v cmake >/dev/null 2>&1 || need+=(cmake)
command -v ninja >/dev/null 2>&1 || need+=(ninja)
if ! command -v clang++ >/dev/null 2>&1 && ! command -v c++ >/dev/null 2>&1; then
  need+=(clang)
fi
command -v node >/dev/null 2>&1 || need+=(nodejs-lts)
command -v python3 >/dev/null 2>&1 || need+=(python)
command -v pkg-config >/dev/null 2>&1 || need+=(pkg-config)

if [ ${#need[@]} -gt 0 ]; then
  log "安装依赖: ${need[*]}"
  pkg install -y "${need[@]}" || die "pkg install 失败"
  hash -r 2>/dev/null || true
fi

need_lib=()
libdir="${PREFIX}/lib"
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists sqlite3 2>/dev/null; then
  :
elif [ -f "$libdir/libsqlite3.so" ]; then
  :
else
  need_lib+=(sqlite)
fi
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists openssl 2>/dev/null; then
  :
elif [ -f "$libdir/libcrypto.so" ]; then
  :
else
  need_lib+=(openssl)
fi

if [ ${#need_lib[@]} -gt 0 ]; then
  log "安装库: ${need_lib[*]}"
  pkg install -y "${need_lib[@]}" || die "pkg install 失败"
  hash -r 2>/dev/null || true
fi

target=""
if git rev-parse --show-toplevel >/dev/null 2>&1; then
  top="$(git rev-parse --show-toplevel)"
  if [ "$(basename "$top")" = "$REPO_NAME" ]; then
    target="$top"
  fi
fi

if [ -z "$target" ]; then
  if [ -d "$REPO_NAME" ]; then
    if git -C "$REPO_NAME" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
      target="$(cd "$REPO_NAME" && pwd)"
    else
      die "目录 $REPO_NAME 已存在但不是 git 仓库"
    fi
  else
    check_symlink_dir "$PWD"
    log "克隆 $REPO_URL → $PWD/$REPO_NAME"
    git clone -- "$REPO_URL" "$REPO_NAME" || die "git clone 失败"
    target="$(cd "$REPO_NAME" && pwd)"
  fi
fi

cd "$target"

if [ -d .git ]; then
  pull_remote=""
  branch="$(git rev-parse --abbrev-ref HEAD 2>/dev/null || true)"
  if [ -n "$branch" ] && [ "$branch" != "HEAD" ]; then
    pull_remote="$(git config --get "branch.$branch.remote" 2>/dev/null || true)"
  fi
  if [ -z "$pull_remote" ]; then
    pull_remote="origin"
  fi
  pull_url="$(git remote get-url "$pull_remote" 2>/dev/null || true)"
  if [ -n "$pull_url" ]; then
    case "$pull_url" in
      -*) die "非法 remote URL: $pull_url" ;;
      https://*|http://*|git://*|ssh://*|git@*|/*|./*|../*) ;;
      *) die "不支持的 remote URL 协议: $pull_url" ;;
    esac
    if [ "$pull_url" != "$DEFAULT_REPO_URL" ]; then
      warn "remote '$pull_remote' 非官方: $pull_url"
    fi
  fi
  log "更新仓库（remote: $pull_remote）..."
  git pull --ff-only || die "git pull 失败，请手动检查仓库状态后重试"
fi

if [ ! -f build-for-termux.sh ]; then
  die "仓库内缺少 build-for-termux.sh，无法继续。仓库位置: $target"
fi

export FLORRIO_BOOTSTRAP_SCRIPT="$SCRIPT_ABS"
log "执行仓库内构建脚本"
exec bash build-for-termux.sh --continue "$@"
