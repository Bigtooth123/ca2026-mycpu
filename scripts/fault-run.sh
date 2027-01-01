#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Run a fault case of software/threadx/faults/ on a model and turn its output
# into one outcome, and keep the outcomes in results/faults.csv.
#
# Usage: fault-run.sh run <Vsim> <elf> <config>     print one row of the CSV
#        fault-run.sh merge <new.csv> <faults.csv>  replace the rows of the
#                                                   configuration of new.csv
#        fault-run.sh compare <faults.csv> <expected.csv> <config>
#                                                   list the cells that differ
#                                                   from the predictions
#
# The rows are case,config,outcome,detail. A case is named from its ELF: c03 is
# C3 and c13_k7 is C13-k7. The outcome comes from the exit code and the last
# line of the output (fault.h):
#   TAG      exit 4, `tag:` with the address that `expect` printed and mcause 5
#            for the load of C6 and 7 for every store
#   PDV      exit 5, `pdv:`
#   API      exit 0, `api: 0x<status>`: a ThreadX call refused the request
#   MISSED   exit 0, `done`: the case ran to the end
#   INVALID  exit 6, `invalid: <why>`: a precondition of the case does not hold
#   CRASH    anything else, also a `tag:` line with another address or cause

set -u

MAX_CYCLES=${MAX_CYCLES:-20000000}

case_name() {
    local b
    b=$(basename "$1" .elf)
    if [[ $b =~ ^c([0-9]+)_k([0-9]+)$ ]]; then
        echo "C$((10#${BASH_REMATCH[1]}))-k${BASH_REMATCH[2]}"
    elif [[ $b =~ ^c([0-9]+)$ ]]; then
        echo "C$((10#${BASH_REMATCH[1]}))"
    else
        echo "$b"
    fi
}

run() {
    local vsim=$1 elf=$2 config=$3 name out rc last expect outcome detail
    local addr cause want
    name=$(case_name "$elf")
    out=$("$vsim" "+elf=$elf" "+max-cycles=$MAX_CYCLES" 2>/dev/null)
    rc=$?
    last=$(printf '%s\n' "$out" | tail -n 1)
    expect=$(printf '%s\n' "$out" | sed -n 's/^expect //p' | head -n 1)
    outcome=CRASH
    detail="exit $rc: $last"
    if [ "$rc" -eq 4 ] && [[ $last == tag:* ]]; then
        addr=$(sed -n 's/^tag: \(0x[0-9a-f]*\) .*/\1/p' <<<"$last")
        cause=$(sed -n 's/.*mcause=\(0x[0-9a-f]*\).*/\1/p' <<<"$last")
        want=0x00000007
        [ "$name" = C6 ] && want=0x00000005
        if [ "$addr" = "$expect" ] && [ "$cause" = "$want" ]; then
            outcome=TAG
            detail="$addr mcause=$cause"
        else
            detail="tag line $addr mcause=$cause, expected $expect mcause=$want"
        fi
    elif [ "$rc" -eq 5 ] && [[ $last == pdv:* ]]; then
        outcome=PDV
        detail="$last"
    elif [ "$rc" -eq 6 ] && [[ $last == invalid:* ]]; then
        outcome=INVALID
        detail="$last"
    elif [ "$rc" -eq 0 ] && [[ $last == api:* ]]; then
        outcome=API
        detail="$last"
    elif [ "$rc" -eq 0 ] && [ "$last" = done ]; then
        outcome=MISSED
        detail="expect $expect"
    fi
    echo "$name,$config,$outcome,${detail//,/;}"
}

merge() {
    local new=$1 all=$2 config tmp
    config=$(sed -n '1p' "$new" | cut -d, -f2)
    tmp=$(mktemp)
    {
        echo "case,config,outcome,detail"
        {
            [ -f "$all" ] && tail -n +2 "$all" | awk -F, -v c="$config" '$2 != c'
            cat "$new"
        } | sort -t, -k2,2 -k1,1V
    } >"$tmp"
    mv "$tmp" "$all"
}

compare() {
    local faults=$1 expected=$2 config=$3
    awk -F, -v config="$config" '
        NR == FNR {
            if (FNR == 1) { for (i = 1; i <= NF; i++) if (toupper($i) == toupper(config)) col = i; next }
            want[$1] = $col; next
        }
        FNR > 1 && $2 == config {
            n++
            if (want[$1] == $3) ok++
            else { print "  " $1 ": predicted " want[$1] ", got " $3 "  (" $4 ")"; bad++ }
        }
        END { printf "%s: %d of %d cases as predicted\n", config, ok, n }
    ' "$expected" "$faults"
}

case ${1:-} in
run) [ $# -eq 4 ] && run "$2" "$3" "$4" ;;
merge) [ $# -eq 3 ] && merge "$2" "$3" ;;
compare) [ $# -eq 4 ] && compare "$2" "$3" "$4" ;;
*)
    sed -n '4,13p' "$0" >&2
    exit 2
    ;;
esac
