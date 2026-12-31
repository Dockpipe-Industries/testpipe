# Source from Bash. Send operations to testpipe_finish through a pipe.
testpipe_operation() {
    local operation=$1 field
    shift
    printf '%s' "$operation"
    for field in "$@"; do
        printf '\t'
        printf '%s' "$field" | od -An -v -tx1 | tr -d ' \n'
    done
    printf '\n'
}

testpipe_finish() {
    local python=python3
    if [[ ${OS:-} == Windows_NT ]]; then
        python=python
    fi
    { cat; printf 'finish\n'; } | "$python" -m testpipe_native
}
