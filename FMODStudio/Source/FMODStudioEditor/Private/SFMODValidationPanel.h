#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SWindow;

class SFMODValidationPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFMODValidationPanel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    EAppReturnType::Type ReturnValue = EAppReturnType::No;

    TSharedPtr<SWindow> DialogWindow;
};
