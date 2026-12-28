#!/bin/sh
set -eu
cd "$(dirname "$0")"
context=${DOCKER_CONTEXT:-colima}
image=${LATENIGHTFM_IMAGE:-melodee-builder}
case " $* " in *" sp16"*) image=sp16-toolchain:gcc11-egl;; esac
hook="${SP16_JOB_HOOK:-$HOME/Library/Application Support/hdslave-development/test-job.sh}"
if [ -r "$hook" ]; then
    . "$hook"
    sp16_test_job "$PWD" --colima shared --docker-context "$context" -- "$PWD/build.sh" "$@"
fi
if [ "$#" -eq 0 ]; then set -- all test; fi
exec docker --context "$context" run --rm --network none -v "$PWD:/work" -w /work "$image" make -j2 "$@"
