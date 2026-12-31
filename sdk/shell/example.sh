#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/testpipe.sh"
{
    testpipe_operation create 'Thermal Ω'
    testpipe_operation context os local
    testpipe_operation campaign Smoke rev-1
    testpipe_operation result cpu freeze passed ''
    testpipe_operation evidence log '0 °C'
    testpipe_operation assert_true cold true
    testpipe_operation result cpu boil passed ''
    testpipe_operation assert_equal degrees 100 99
} | testpipe_finish
