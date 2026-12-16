#!/usr/bin/env bash
# Temporary probe for the animtimeline-prep package (not committed). Runs in the margen-vendor container.
set -u
cd /margen
B=/cache/htmlcss
W=webkit/Source/WebCore
A=$W/animation
export BUILD_DIR=$B SYNTAX_JOBS=$(nproc) SYNTAX_LINES=60
CHANGED="BlendingKeyframes.h BlendingKeyframes.cpp KeyframeEffect.cpp WebAnimationTime.h WebAnimationTime.cpp WebAnimationUtilities.h"

echo "=== 1. integrated tree: every animation/ TU, the outside users of the changed headers, and their bundles"
bundles=$(find $B -name 'UnifiedSource*.cpp' -path '*WebCore*' | xargs grep -lE 'animation/(BlendingKeyframes|KeyframeEffect|WebAnimationTime|WebAnimationUtilities)\.cpp' | sort -u)
echo "bundles: $bundles"
SYNTAX_GREP='error|fatal' scripts/syntax-check.sh --built $A $W/style/StyleResolver.cpp $W/page/DocumentPageRuntime.cpp \
  $W/stylecompose/StyleAnimationCoordinator.cpp $W/stylecompose/DocumentUpdateDriver.cpp $W/stylecompose/StyleTreeResolver.cpp \
  $W/platform/animation/AcceleratedEffect.cpp $W/paint/g5/a2/RenderElementPaint.cpp $W/rendering/RenderLayerBacking.cpp
echo "--- bundles"
SYNTAX_GREP='error|fatal' scripts/syntax-check.sh $bundles

echo "=== 2. animation runtime headers removed"
KEEP=" WebAnimationTypes.h WebAnimationTime.h AnimationMalloc.h CompositeOperationParsing.h BlendingKeyframes.h KeyframeInterpolation.h "
n=0
for h in $A/*.h; do
  b=$(basename "$h")
  case "$KEEP" in *" $b "*) continue ;; esac
  rm -f "$h"; n=$((n+1))
  find $B -name "$b" -delete
done
echo "removed $n runtime headers (and their copies in the build tree); kept:$KEEP"
probe() {
  SYNTAX_GREP='error|fatal|included from' scripts/syntax-check.sh --built $W/style $A/BlendingKeyframes.cpp $A/WebAnimationTime.cpp \
    $A/KeyframeInterpolation.cpp $A/AnimationMalloc.cpp
}
mkdir -p /tmp/mine
for f in $CHANGED; do cp $A/$f /tmp/mine/$f; git show 351829592d01ca192333982c1ade4578f02256ec:$A/$f > $A/$f; done
echo "=== 2a. BEFORE (animation files as on main)"
probe
for f in $CHANGED; do cp /tmp/mine/$f $A/$f; done
echo "=== 2b. AFTER (this branch)"
probe
