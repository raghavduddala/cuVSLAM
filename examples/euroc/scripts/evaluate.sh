#!/bin/bash
# Evaluation script for cuVSLAM on EuRoC datasets.
# Runs track_euroc on specified sequences and saves estimated trajectories
# in EuRoC CSV format for evaluation with evo.
#
# Usage:
#   ./evaluate.sh <dataset_root> [sequence_names...]
#
# Examples:
#   ./evaluate.sh machine_hall MH_01_easy MH_02_easy
#   ./evaluate.sh machine_hall                          # runs all sequences found

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"
BINARY="$REPO_ROOT/build/bin/track_euroc"
RESULTS_DIR="$REPO_ROOT/eval_results"

if [ $# -lt 1 ]; then
    echo "Usage: $0 <dataset_root> [sequence_names...]"
    echo "  dataset_root: path to dataset folder (e.g., machine_hall, vicon_room1)"
    echo "  sequence_names: optional list of sequences (default: all found in dataset_root)"
    exit 1
fi

DATASET_ROOT="$1"
shift

# Resolve dataset root to absolute path
if [[ ! "$DATASET_ROOT" = /* ]]; then
    DATASET_ROOT="$REPO_ROOT/$DATASET_ROOT"
fi

if [ ! -d "$DATASET_ROOT" ]; then
    echo "Error: Dataset root not found: $DATASET_ROOT"
    exit 1
fi

if [ ! -f "$BINARY" ]; then
    echo "Error: track_euroc binary not found at $BINARY"
    echo "Build with: cd build && cmake .. && make -j\$(nproc) track_euroc"
    exit 1
fi

# Get sequences: from args or auto-detect
if [ $# -gt 0 ]; then
    SEQUENCES=("$@")
else
    SEQUENCES=()
    for dir in "$DATASET_ROOT"/*/; do
        if [ -d "$dir/mav0" ]; then
            SEQUENCES+=("$(basename "$dir")")
        fi
    done
fi

if [ ${#SEQUENCES[@]} -eq 0 ]; then
    echo "Error: No sequences found in $DATASET_ROOT"
    exit 1
fi

echo "========================================"
echo "cuVSLAM EuRoC Trajectory Export"
echo "========================================"
echo "Dataset root: $DATASET_ROOT"
echo "Sequences: ${SEQUENCES[*]}"
echo "Results dir: $RESULTS_DIR"
echo "========================================"

mkdir -p "$RESULTS_DIR"

for SEQ in "${SEQUENCES[@]}"; do
    SEQ_PATH="$DATASET_ROOT/$SEQ/mav0"
    GT_FILE="$SEQ_PATH/state_groundtruth_estimate0/data.csv"
    EST_FILE="$RESULTS_DIR/${SEQ}_estimated.csv"

    echo ""
    echo "--- Processing: $SEQ ---"

    if [ ! -d "$SEQ_PATH" ]; then
        echo "Warning: Sequence path not found: $SEQ_PATH, skipping."
        continue
    fi

    # Run cuVSLAM tracker
    echo "Running cuVSLAM on $SEQ..."
    "$BINARY" "$SEQ_PATH" --save_trajectory "$EST_FILE"

    if [ ! -f "$EST_FILE" ]; then
        echo "Error: Trajectory file was not created for $SEQ"
        continue
    fi

    echo "Trajectory saved: $EST_FILE ($(wc -l < "$EST_FILE") lines)"
    echo "Ground truth: $GT_FILE"
    echo ""
    echo "To evaluate with evo, run:"
    echo "  evo_ape euroc $GT_FILE $EST_FILE"
done

echo ""
echo "========================================"
echo "Done. Trajectories saved in: $RESULTS_DIR"
echo "========================================"
