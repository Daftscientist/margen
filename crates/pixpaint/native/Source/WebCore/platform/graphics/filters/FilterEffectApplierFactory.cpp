// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "FilterEffectApplierFactory.h"

#include "FEBlend.h"
#include "FEColorMatrix.h"
#include "FEComponentTransfer.h"
#include "FEComposite.h"
#include "FEConvolveMatrix.h"
#include "FEDisplacementMap.h"
#include "FEDropShadow.h"
#include "FEFlood.h"
#include "FEGaussianBlur.h"
#include "FEImage.h"
#include "FEMerge.h"
#include "FEMorphology.h"
#include "FEOffset.h"
#include "FETile.h"
#include "FETurbulence.h"
#include "FELighting.h"
#include "SourceAlpha.h"
#include "SourceGraphic.h"
#include "FEDiffuseLighting.h"
#include "FESpecularLighting.h"
#include "FilterEffect.h"
#include "FilterRenderingMode.h"
#include "FEBlendNeonApplier.h"
#include "FEBlendSoftwareApplier.h"
#include "FEColorMatrixSoftwareApplier.h"
#include "FEComponentTransferSoftwareApplier.h"
#include "FECompositeNeonArithmeticApplier.h"
#include "FECompositeSoftwareApplier.h"
#include "FECompositeSoftwareArithmeticApplier.h"
#include "FEConvolveMatrixSoftwareApplier.h"
#include "FEDisplacementMapSoftwareApplier.h"
#include "FEDropShadowSoftwareApplier.h"
#include "FEFloodSoftwareApplier.h"
#include "FEGaussianBlurSoftwareApplier.h"
#include "FEImageSoftwareApplier.h"
#include "FELightingNeonParallelApplier.h"
#include "FELightingSoftwareParallelApplier.h"
#include "FEMergeSoftwareApplier.h"
#include "FEMorphologySoftwareApplier.h"
#include "FEOffsetSoftwareApplier.h"
#include "FETileSoftwareApplier.h"
#include "FETurbulenceSoftwareApplier.h"
#include "SourceAlphaSoftwareApplier.h"
#include "SourceGraphicSoftwareApplier.h"

#if USE(CORE_IMAGE)
#include "FEBlendCoreImageApplier.h"
#include "FEColorMatrixCoreImageApplier.h"
#include "FEComponentTransferCoreImageApplier.h"
#include "FECompositeCoreImageApplier.h"
#include "FEConvolveMatrixCoreImageApplier.h"
#include "FEDisplacementMapCoreImageApplier.h"
#include "FEDropShadowCoreImageApplier.h"
#include "FEFloodCoreImageApplier.h"
#include "FEGaussianBlurCoreImageApplier.h"
#include "FEImageCoreImageApplier.h"
#include "FEMergeCoreImageApplier.h"
#include "FEMorphologyCoreImageApplier.h"
#include "FEOffsetCoreImageApplier.h"
#include "FETileCoreImageApplier.h"
#include "FETurbulenceCoreImageApplier.h"
#include "FELightingCoreImageApplier.h"
#include "SourceAlphaCoreImageApplier.h"
#include "SourceGraphicCoreImageApplier.h"
#endif

#if USE(SKIA)
#include "FEColorMatrixSkiaApplier.h"
#include "FEComponentTransferSkiaApplier.h"
#include "FEDropShadowSkiaApplier.h"
#include "FEGaussianBlurSkiaApplier.h"
#include "SourceGraphicSkiaApplier.h"
#endif

namespace WebCore {

// G3 Z2 (G6 P9, S8): the bodies of the createAcceleratedApplier/createSoftwareApplier overrides of every filter effect, moved unchanged
// (the effect is the argument instead of *this). SkiaPaintBackend::createFilterEffectApplier calls createFilterEffectApplier below; the
// effects name no applier, so the filter model (svgdom) reaches no applier body.

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEBlend& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEBlendCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEBlend& effect)
{
#if HAVE(ARM_NEON_INTRINSICS)
    return FilterEffectApplier::create<FEBlendNeonApplier>(effect);
#else
    return FilterEffectApplier::create<FEBlendSoftwareApplier>(effect);
#endif
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEColorMatrix& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEColorMatrixCoreImageApplier>(effect);
#elif USE(SKIA)
    return FilterEffectApplier::create<FEColorMatrixSkiaApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEColorMatrix& effect)
{
#if USE(SKIA)
    return FilterEffectApplier::create<FEColorMatrixSkiaApplier>(effect);
#else
    return FilterEffectApplier::create<FEColorMatrixSoftwareApplier>(effect);
#endif
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEComponentTransfer& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEComponentTransferCoreImageApplier>(effect);
#elif USE(SKIA)
    return FilterEffectApplier::create<FEComponentTransferSkiaApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEComponentTransfer& effect)
{
#if USE(SKIA)
    return FilterEffectApplier::create<FEComponentTransferSkiaApplier>(effect);
#else
    return FilterEffectApplier::create<FEComponentTransferSoftwareApplier>(effect);
#endif
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEComposite& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FECompositeCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEComposite& effect)
{
    if (effect.operation() != CompositeOperationType::FECOMPOSITE_OPERATOR_ARITHMETIC)
        return FilterEffectApplier::create<FECompositeSoftwareApplier>(effect);
#if HAVE(ARM_NEON_INTRINSICS)
    return FilterEffectApplier::create<FECompositeNeonArithmeticApplier>(effect);
#else
    return FilterEffectApplier::create<FECompositeSoftwareArithmeticApplier>(effect);
#endif
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEConvolveMatrix& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEConvolveMatrixCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEConvolveMatrix& effect)
{
    return FilterEffectApplier::create<FEConvolveMatrixSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEDisplacementMap& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEDisplacementMapCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEDisplacementMap& effect)
{
    return FilterEffectApplier::create<FEDisplacementMapSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEDropShadow& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEDropShadowCoreImageApplier>(effect);
#elif USE(SKIA)
    return FilterEffectApplier::create<FEDropShadowSkiaApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEDropShadow& effect)
{
#if USE(SKIA)
    return FilterEffectApplier::create<FEDropShadowSkiaApplier>(effect);
#else
    return FilterEffectApplier::create<FEDropShadowSoftwareApplier>(effect);
#endif
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEFlood& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEFloodCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEFlood& effect)
{
    return FilterEffectApplier::create<FEFloodSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEGaussianBlur& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEGaussianBlurCoreImageApplier>(effect);
#elif USE(SKIA)
    return FilterEffectApplier::create<FEGaussianBlurSkiaApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEGaussianBlur& effect)
{
#if USE(SKIA)
    if (effect.edgeMode() == EdgeModeType::None)
        return FilterEffectApplier::create<FEGaussianBlurSkiaApplier>(effect);
#endif
    return FilterEffectApplier::create<FEGaussianBlurSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEImage& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEImageCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEImage& effect)
{
    return FilterEffectApplier::create<FEImageSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEMerge& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEMergeCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEMerge& effect)
{
    return FilterEffectApplier::create<FEMergeSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEMorphology& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEMorphologyCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEMorphology& effect)
{
    return FilterEffectApplier::create<FEMorphologySoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FEOffset& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FEOffsetCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FEOffset& effect)
{
    return FilterEffectApplier::create<FEOffsetSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FETile& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FETileCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FETile& effect)
{
    return FilterEffectApplier::create<FETileSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FETurbulence& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FETurbulenceCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FETurbulence& effect)
{
    return FilterEffectApplier::create<FETurbulenceSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const FELighting& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<FELightingCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const FELighting& effect)
{
#if (CPU(ARM_NEON) && CPU(ARM_TRADITIONAL) && COMPILER(GCC_COMPATIBLE))
    return FilterEffectApplier::create<FELightingNeonParallelApplier>(effect);
#else
    return FilterEffectApplier::create<FELightingSoftwareParallelApplier>(effect);
#endif
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const SourceAlpha& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<SourceAlphaCoreImageApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const SourceAlpha& effect)
{
    return FilterEffectApplier::create<SourceAlphaSoftwareApplier>(effect);
}

static std::unique_ptr<FilterEffectApplier> createAcceleratedApplier(const SourceGraphic& effect)
{
#if USE(CORE_IMAGE)
    return FilterEffectApplier::create<SourceGraphicCoreImageApplier>(effect);
#elif USE(SKIA)
    return FilterEffectApplier::create<SourceGraphicSkiaApplier>(effect);
#else
    return nullptr;
#endif
}

static std::unique_ptr<FilterEffectApplier> createSoftwareApplier(const SourceGraphic& effect)
{
#if USE(SKIA)
    return FilterEffectApplier::create<SourceGraphicSkiaApplier>(effect);
#else
    return FilterEffectApplier::create<SourceGraphicSoftwareApplier>(effect);
#endif
}

std::unique_ptr<FilterEffectApplier> createFilterEffectApplier(const FilterEffect& effect, FilterRenderingMode mode)
{
    bool accelerated = mode == FilterRenderingMode::Accelerated;
    ASSERT(accelerated || mode == FilterRenderingMode::Software);
    switch (effect.filterType()) {
    case FilterFunction::Type::FEBlend:
        return accelerated ? createAcceleratedApplier(downcast<FEBlend>(effect)) : createSoftwareApplier(downcast<FEBlend>(effect));
    case FilterFunction::Type::FEColorMatrix:
        return accelerated ? createAcceleratedApplier(downcast<FEColorMatrix>(effect)) : createSoftwareApplier(downcast<FEColorMatrix>(effect));
    case FilterFunction::Type::FEComponentTransfer:
        return accelerated ? createAcceleratedApplier(downcast<FEComponentTransfer>(effect)) : createSoftwareApplier(downcast<FEComponentTransfer>(effect));
    case FilterFunction::Type::FEComposite:
        return accelerated ? createAcceleratedApplier(downcast<FEComposite>(effect)) : createSoftwareApplier(downcast<FEComposite>(effect));
    case FilterFunction::Type::FEConvolveMatrix:
        return accelerated ? createAcceleratedApplier(downcast<FEConvolveMatrix>(effect)) : createSoftwareApplier(downcast<FEConvolveMatrix>(effect));
    case FilterFunction::Type::FEDisplacementMap:
        return accelerated ? createAcceleratedApplier(downcast<FEDisplacementMap>(effect)) : createSoftwareApplier(downcast<FEDisplacementMap>(effect));
    case FilterFunction::Type::FEDropShadow:
        return accelerated ? createAcceleratedApplier(downcast<FEDropShadow>(effect)) : createSoftwareApplier(downcast<FEDropShadow>(effect));
    case FilterFunction::Type::FEFlood:
        return accelerated ? createAcceleratedApplier(downcast<FEFlood>(effect)) : createSoftwareApplier(downcast<FEFlood>(effect));
    case FilterFunction::Type::FEGaussianBlur:
        return accelerated ? createAcceleratedApplier(downcast<FEGaussianBlur>(effect)) : createSoftwareApplier(downcast<FEGaussianBlur>(effect));
    case FilterFunction::Type::FEImage:
        return accelerated ? createAcceleratedApplier(downcast<FEImage>(effect)) : createSoftwareApplier(downcast<FEImage>(effect));
    case FilterFunction::Type::FEMerge:
        return accelerated ? createAcceleratedApplier(downcast<FEMerge>(effect)) : createSoftwareApplier(downcast<FEMerge>(effect));
    case FilterFunction::Type::FEMorphology:
        return accelerated ? createAcceleratedApplier(downcast<FEMorphology>(effect)) : createSoftwareApplier(downcast<FEMorphology>(effect));
    case FilterFunction::Type::FEOffset:
        return accelerated ? createAcceleratedApplier(downcast<FEOffset>(effect)) : createSoftwareApplier(downcast<FEOffset>(effect));
    case FilterFunction::Type::FETile:
        return accelerated ? createAcceleratedApplier(downcast<FETile>(effect)) : createSoftwareApplier(downcast<FETile>(effect));
    case FilterFunction::Type::FETurbulence:
        return accelerated ? createAcceleratedApplier(downcast<FETurbulence>(effect)) : createSoftwareApplier(downcast<FETurbulence>(effect));
    case FilterFunction::Type::FEDiffuseLighting:
    case FilterFunction::Type::FESpecularLighting:
        return accelerated ? createAcceleratedApplier(static_cast<const FELighting&>(effect)) : createSoftwareApplier(static_cast<const FELighting&>(effect));
    case FilterFunction::Type::SourceAlpha:
        return accelerated ? createAcceleratedApplier(downcast<SourceAlpha>(effect)) : createSoftwareApplier(downcast<SourceAlpha>(effect));
    case FilterFunction::Type::SourceGraphic:
        return accelerated ? createAcceleratedApplier(downcast<SourceGraphic>(effect)) : createSoftwareApplier(downcast<SourceGraphic>(effect));
    case FilterFunction::Type::CSSFilterRenderer:
    case FilterFunction::Type::SVGFilterRenderer:
        break;
    }
    ASSERT_NOT_REACHED();
    return nullptr;
}

} // namespace WebCore
