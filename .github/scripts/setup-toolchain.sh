#!/usr/bin/env bash
# Installs what the strict build needs on a Debian or Ubuntu CI machine:
# CMake, Ninja, cppcheck, Doxygen, lizard, gcovr and LLVM (clang, clang-tidy,
# llvm-cov, llvm-profdata).
#
#   setup-toolchain.sh <gcc|clang> <llvm major version>
#
# GCC itself comes from the job's container image.
set -euxo pipefail

compiler="$1"
llvm_version="$2"

sudo=""
if [ "$(id -u)" -ne 0 ]; then sudo="sudo"; fi

export DEBIAN_FRONTEND=noninteractive
$sudo apt-get update -qq
$sudo apt-get install -y -qq --no-install-recommends \
  ca-certificates curl wget gnupg lsb-release \
  git make cppcheck ccache doxygen graphviz

# CMake, Ninja and the Python tools at their current releases, installed with
# uv (which also fetches a Python for them)
wget -qO- https://astral.sh/uv/install.sh | sh
export PATH="$HOME/.local/bin:$PATH"
for tool in cmake ninja lizard "gcovr>=8"; do
  uv tool install --quiet "$tool"
done
echo "$HOME/.local/bin" >> "$GITHUB_PATH"

# LLVM from apt.llvm.org. clang-tidy is used with both compilers.
codename="$(lsb_release -cs)"
wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | $sudo tee /etc/apt/trusted.gpg.d/apt.llvm.org.asc > /dev/null
echo "deb http://apt.llvm.org/$codename/ llvm-toolchain-$codename-$llvm_version main" \
  | $sudo tee /etc/apt/sources.list.d/llvm.list > /dev/null
$sudo apt-get update -qq
$sudo apt-get install -y -qq --no-install-recommends \
  "clang-$llvm_version" "clang-tidy-$llvm_version" "libclang-rt-$llvm_version-dev" "llvm-$llvm_version"
echo "/usr/lib/llvm-$llvm_version/bin" >> "$GITHUB_PATH"

if [ "$compiler" = "clang" ]; then
  echo "CC=clang" >> "$GITHUB_ENV"
  echo "CXX=clang++" >> "$GITHUB_ENV"
else
  echo "CC=gcc" >> "$GITHUB_ENV"
  echo "CXX=g++" >> "$GITHUB_ENV"
fi
