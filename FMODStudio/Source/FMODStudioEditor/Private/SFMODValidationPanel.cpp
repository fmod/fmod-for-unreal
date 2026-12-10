#include "SFMODValidationPanel.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/Paths.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FMODValidationPanel"

void SFMODValidationPanel::Construct(const FArguments& InArgs)
{
    const FString FMODPath = FPaths::ConvertRelativePathToFull(
        FPaths::ProjectContentDir() / TEXT("FMOD"));

    const FText CopyableText = FText::FromString(FMODPath);

    ChildSlot
    [
        SNew(SVerticalBox)

        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(16.0f)
        [
            SNew(STextBlock)
            .Text(LOCTEXT("StudioNotRunning",
                "Failed to connect to an FMOD Studio instance.\n\n"
                "The scripting server may be disabled under "
                "Preferences -> Interface -> Scripting Server, "
                "or FMOD Studio may be closed.\n\n"
                "Only some validation will occur. "
                "Do you want to continue anyway?"))
            .AutoWrapText(true)
        ]

        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(16.0f, 4.0f, 16.0f, 8.0f)
        [
            SNew(SHorizontalBox)

            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("TargetBuildDirectory",
                "Target Build Bank Directory: "))
            ]

            + SHorizontalBox::Slot()
            .FillWidth(1.0f)
            .VAlign(VAlign_Center)
            [
                SNew(SEditableText)
                .Text(CopyableText)
                .IsReadOnly(true)
            ]
        ]

        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Right)
        .Padding(16.0f)
        [
            SNew(SHorizontalBox)

            + SHorizontalBox::Slot()
            .AutoWidth()
            .Padding(4.0f)
            [
                SNew(SButton)
                .Text(LOCTEXT("CopyButton", "Copy"))
                .OnClicked_Lambda([CopyableText]()
                {
                    FPlatformApplicationMisc::ClipboardCopy(
                        *CopyableText.ToString());

                    return FReply::Handled();
                })
            ]

            + SHorizontalBox::Slot()
            .AutoWidth()
            .Padding(4.0f)
            [
                SNew(SButton)
                .Text(LOCTEXT("YesButton", "Yes"))
                .OnClicked_Lambda([this]()
                {
                    ReturnValue = EAppReturnType::Yes;

                    if (DialogWindow.IsValid())
                    {
                        DialogWindow->RequestDestroyWindow();
                    }

                    return FReply::Handled();
                })
            ]

            + SHorizontalBox::Slot()
            .AutoWidth()
            .Padding(4.0f)
            [
                SNew(SButton)
                .Text(LOCTEXT("NoButton", "No"))
                .OnClicked_Lambda([this]()
                {
                    ReturnValue = EAppReturnType::No;

                    if (DialogWindow.IsValid())
                    {
                        DialogWindow->RequestDestroyWindow();
                    }

                    return FReply::Handled();
                })
            ]
        ]
    ];
}

#undef LOCTEXT_NAMESPACE