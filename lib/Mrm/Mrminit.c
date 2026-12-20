/* 
 * Motif
 *
 * Copyright (c) 1987-2012, The Open Group. All rights reserved.
 *
 * These libraries and programs are free software; you can
 * redistribute them and/or modify them under the terms of the GNU
 * Lesser General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * These libraries and programs are distributed in the hope that
 * they will be useful, but WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 * PURPOSE. See the GNU Lesser General Public License for more
 * details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with these librararies and programs; if not, write
 * to the Free Software Foundation, Inc., 51 Franklin Street, Fifth
 * Floor, Boston, MA 02110-1301 USA
 */ 
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif


#ifdef REV_INFO
#ifndef lint
static char rcsid[] = "$TOG: Mrminit.c /main/14 1999/05/19 15:25:33 mgreess $"
#endif
#endif

/*
 *++
 *  FACILITY:
 *
 *      UIL Resource Manager (URM):
 *
 *  ABSTRACT:
 *
 *	This contains only the top-level routine MrmIntialize. It can be 
 *	modified by vendors as needed to add or remove widgets being \
 *	initialized for URM facilities. This routine is normally accessible to
 *	and used by an application at runtime to access URM facilities.
 *
 *--
 */


/*
 *
 *  INCLUDE FILES
 *
 */

#include <Mrm/MrmAppl.h>
#include <Mrm/Mrm.h>

#include <X11/IntrinsicP.h>
#include <X11/CoreP.h>
#include <X11/CompositeP.h>
#include <X11/ConstrainP.h>
#include <X11/ShellP.h>
#include <X11/VendorP.h>
#include <X11/RectObjP.h>

#ifdef DXM_V11
#include <DXm/DXmHelpB.h>
#include <DXm/DXmHelpBp.h>
#endif

#include <Xm/XmP.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/LabelGP.h>
#include <Xm/LabelP.h>
#include <Xm/RowColumn.h>
#include <Xm/RowColumnP.h>
#include <Xm/ArrowB.h>
#include <Xm/ArrowBG.h>
#include <Xm/ArrowBGP.h>
#include <Xm/ArrowBP.h>
#include <Xm/AtomMgr.h>
#include <Xm/BulletinB.h>
#include <Xm/BulletinBP.h>
#include <Xm/ButtonBox.h>
#include <Xm/ButtonBoxP.h>
#include <Xm/CascadeB.h>
#include <Xm/CascadeBG.h>
#include <Xm/CascadeBGP.h>
#include <Xm/CascadeBP.h>
#include <Xm/Command.h>
#include <Xm/CommandP.h>
#include <Xm/ColorS.h>
#include <Xm/ColorSP.h>
#include <Xm/CutPaste.h>
#include <Xm/DataF.h>
#include <Xm/DataFP.h>
#include <Xm/DialogS.h>
#include <Xm/DialogSP.h>
#include <Xm/DrawingA.h>
#include <Xm/DrawingAP.h>
#include <Xm/DrawnB.h>
#include <Xm/DrawnBP.h>
#include <Xm/MultiList.h>
#include <Xm/MultiListP.h>
#include <Xm/DropDown.h>
#include <Xm/DropDownP.h>
#include <Xm/FileSB.h>
#include <Xm/FileSBP.h>
#include <Xm/FontS.h>
#include <Xm/FontSP.h>
#include <Xm/Form.h>
#include <Xm/FormP.h>
#include <Xm/Frame.h>
#include <Xm/FrameP.h>
#include <Xm/IconButton.h>
#include <Xm/IconButtonP.h>
#include <Xm/IconBox.h>
#include <Xm/IconBoxP.h>
#include <Xm/List.h>
#include <Xm/ListP.h>
#include <Xm/MainW.h>
#include <Xm/MainWP.h>
#include <Xm/MenuShell.h>
#include <Xm/MenuShellP.h>
#include <Xm/MessageB.h>
#include <Xm/MessageBP.h>
#include <Xm/Outline.h>
#include <Xm/OutlineP.h>
#include <Xm/Paned.h>
#include <Xm/PanedP.h>
#include <Xm/PanedW.h>
#include <Xm/PanedWP.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/PushBGP.h>
#include <Xm/PushBP.h>
#include <Xm/SashP.h>
#include <Xm/Scale.h>
#include <Xm/ScaleP.h>
#include <Xm/ScrollBar.h>
#include <Xm/ScrollBarP.h>
#include <Xm/ScrolledW.h>
#include <Xm/ScrolledWP.h>
#include <Xm/SelectioBP.h>
#include <Xm/SelectioB.h>
#include <Xm/SeparatoG.h>
#include <Xm/SeparatoGP.h>
#include <Xm/Separator.h>
#include <Xm/SeparatorP.h>
#include <Xm/TabBox.h>
#include <Xm/TabBoxP.h>
#include <Xm/TabStack.h>
#include <Xm/TabStackP.h>
#include <Xm/Text.h>
#include <Xm/TextFP.h>
#include <Xm/TextP.h>
#include <Xm/TextOutP.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBG.h>
#include <Xm/ToggleBGP.h>
#include <Xm/ToggleBP.h>
#include <Xm/TreeP.h>
#include <Xm/Tree.h>
#include <Xm/ComboBoxP.h>
#include <Xm/ContainerP.h>
#include <Xm/NotebookP.h>
#include <Xm/SpinBP.h>
#include <Xm/SSpinBP.h>
#include <Xm/IconGP.h>

#include <Xm/Column.h>
#include <Xm/ColumnP.h>

#include <Xm/XmAll.h>
#include <Xm/AutoSuggestBoxP.h>
#include <Xm/AvatarP.h>
#include <Xm/BadgeP.h>
#include <Xm/BreadcrumbBarP.h>
#include <Xm/CalendarP.h>
#include <Xm/ChipP.h>
#include <Xm/ColorPickerP.h>
#include <Xm/CommandPaletteP.h>
#include <Xm/DataGridP.h>
#include <Xm/DatePickerP.h>
#include <Xm/DisclosureP.h>
#include <Xm/DividerP.h>
#include <Xm/DockLayoutP.h>
#include <Xm/DropHighlightP.h>
#include <Xm/EmptyStateP.h>
#include <Xm/FlexLayoutP.h>
#include <Xm/FlyoutP.h>
#include <Xm/FormSectionP.h>
#include <Xm/GridLayoutP.h>
#include <Xm/HeaderBarP.h>
#include <Xm/IconLabelP.h>
#include <Xm/InfoBarP.h>
#include <Xm/LabeledScaleP.h>
#include <Xm/LinkP.h>
#include <Xm/NumberBoxP.h>
#include <Xm/OverlayLayoutP.h>
#include <Xm/ProgressBarP.h>
#include <Xm/ProgressRingP.h>
#include <Xm/PromptP.h>
#include <Xm/RatingControlP.h>
#include <Xm/RowActionsP.h>
#include <Xm/SearchBoxP.h>
#include <Xm/SegmentedControlP.h>
#include <Xm/SidebarP.h>
#include <Xm/SkeletonP.h>
#include <Xm/SpinnerP.h>
#include <Xm/SplitLayoutP.h>
#include <Xm/StackLayoutP.h>
#include <Xm/StatusBarP.h>
#include <Xm/StepperP.h>
#include <Xm/TeachingTipP.h>
#include <Xm/TimePickerP.h>
#include <Xm/ToastP.h>
#include <Xm/ToggleSwitchP.h>
#include <Xm/ToolbarP.h>
#include <Xm/TreeViewP.h>

#include <Xm/XmRenderTI.h>
#include <Xm/XmTabListI.h>


/*
 *
 *  TABLE OF CONTENTS
 *
 *	MrmInitialize			Initialize URM internals before use
 *
 */


/*
 *
 *  OWN VARIABLE DECLARATIONS
 *
 */

/*
 * The following flag is set to indicate successful URM initialization
 */
static	Boolean	urm__initialize_complete = FALSE;


/*
 *++
 *  PROCEDURE DESCRIPTION:
 *
 *	MrmInitialize must be called in order to prepare an application to
 *	use URM widget fetching facilities. It initializes the internal data
 *	structures (creating the mapping from class codes to the creation
 *	routine for each builtin widget class) which URM needs in order to 
 *	successfully perform type conversion on arguments, and successfully 
 *	access widget creation facilities. MrmInitialize must be called before
 *	any widgets are	created, whether by URM's fetch mechanisms or directly
 *	by the application. It may be called before or after XtInitialize, and
 *	multiple calls after the first one are benign (no-ops).
 *
 *  FORMAL PARAMETERS:
 *
 *  IMPLICIT INPUTS:
 *
 *  IMPLICIT OUTPUTS:
 *
 *  FUNCTION VALUE:
 *
 *  SIDE EFFECTS:
 *
 *--
 */

/* Resource constructors return their opaque objects through Widget. */
static void FreeRenderTable(Widget object)
{
  XmRenderTableFree((XmRenderTable)object);
}

static void FreeRendition(Widget object)
{
  XmRenditionFree((XmRendition)object);
}

void MrmInitialize (void)
{

  /*
   *  Local variables
   */

  _MrmProcessLock();
  /*
   * Initialize only once
   */
  if ( urm__initialize_complete ) 
    {
      _MrmProcessUnlock();
      return ;
    }
 
  /*
   * Initialize the class descriptors for all the known widgets.
   */
#ifdef DXM_V11
  MrmRegisterClass
    (0, NULL, "DXmCreateHelpWidget", DXmCreateHelp,
     (WidgetClass)&dxmhelpwidgetclassrec);
#endif

  MrmRegisterClass
    (0, NULL, "XmCreateArrowButton", XmCreateArrowButton,
     (WidgetClass)&xmArrowButtonClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateArrowButtonGadget", XmCreateArrowButtonGadget,
     (WidgetClass)&xmArrowButtonGadgetClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateBulletinBoard", XmCreateBulletinBoard,
     (WidgetClass)&xmBulletinBoardClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateBulletinBoardDialog", XmCreateBulletinBoardDialog,
     (WidgetClass)&xmBulletinBoardClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateButtonBox", XmCreateButtonBox,
     (WidgetClass)&xmButtonBoxClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateCascadeButton", XmCreateCascadeButton,
     (WidgetClass)&xmCascadeButtonClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateCascadeButtonGadget", XmCreateCascadeButtonGadget,
     (WidgetClass)&xmCascadeButtonGadgetClassRec);
 
  MrmRegisterClass
    (0, NULL, "XmCreateColumn", XmCreateColumn,
     (WidgetClass)&xmColumnClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateCommand", XmCreateCommand,
     (WidgetClass)&xmCommandClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateCommandDialog", XmCreateCommandDialog,
     (WidgetClass)&xmCommandClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateColorSelector", XmCreateColorSelector,
     (WidgetClass)&xmColorSelectorClassRec);
 
  MrmRegisterClass
    (0, NULL, "XmCreateDataField", XmCreateDataField,
     (WidgetClass)&xmDataFieldClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDialogShell", XmCreateDialogShell,
     (WidgetClass)&xmDialogShellClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDrawingArea", XmCreateDrawingArea,
     (WidgetClass)&xmDrawingAreaClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateMultiList", XmCreateMultiList,
     (WidgetClass)&xmMultiListClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDrawnButton", XmCreateDrawnButton,
     (WidgetClass)&xmDrawnButtonClassRec);
 
   MrmRegisterClass
    (0, NULL, "XmCreateFileSelectionBox", XmCreateFileSelectionBox,
     (WidgetClass)&xmFileSelectionBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateFileSelectionDialog", XmCreateFileSelectionDialog,
     (WidgetClass)&xmFileSelectionBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateForm", XmCreateForm,
     (WidgetClass)&xmFormClassRec);
 
  MrmRegisterClass
    (0, NULL, "XmCreateFontSelector", XmCreateFontSelector,
     (WidgetClass)&xmFontSelectorClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateFormDialog", XmCreateFormDialog,
     (WidgetClass)&xmFormClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateFrame", XmCreateFrame,
     (WidgetClass)&xmFrameClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateIconButton", XmCreateIconButton,
     (WidgetClass)&xmIconButtonClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateIconBox", XmCreateIconBox,
     (WidgetClass)&xmIconBoxClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateLabel", XmCreateLabel,
     (WidgetClass)&xmLabelClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateLabelGadget", XmCreateLabelGadget,
     (WidgetClass)&xmLabelGadgetClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateList", XmCreateList,
     (WidgetClass)&xmListClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateScrolledList", XmCreateScrolledList,
     (WidgetClass)&xmListClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateMainWindow", XmCreateMainWindow,
     (WidgetClass)&xmMainWindowClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateMenuShell", XmCreateMenuShell,
     (WidgetClass)&xmMenuShellClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateMessageBox", XmCreateMessageBox,
     (WidgetClass)&xmMessageBoxClassRec);
 
  MrmRegisterClass
    (0, NULL, "XmCreateOutline", XmCreateOutline,
     (WidgetClass)&xmOutlineClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateMessageDialog", XmCreateMessageDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateErrorDialog", XmCreateErrorDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateInformationDialog", XmCreateInformationDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateQuestionDialog", XmCreateQuestionDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateTemplateDialog", XmCreateTemplateDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateWarningDialog", XmCreateWarningDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateWorkingDialog", XmCreateWorkingDialog,
     (WidgetClass)&xmMessageBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePushButton", XmCreatePushButton,
     (WidgetClass)&xmPushButtonClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePushButtonGadget", XmCreatePushButtonGadget,
     (WidgetClass)&xmPushButtonGadgetClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateRowColumn", XmCreateRowColumn,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateWorkArea", XmCreateWorkArea,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateRadioBox", XmCreateRadioBox,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateMenuBar", XmCreateMenuBar,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateOptionMenu", XmCreateOptionMenu,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePopupMenu", XmCreatePopupMenu,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePulldownMenu", XmCreatePulldownMenu,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSimpleCheckBox", XmCreateSimpleCheckBox,
     (WidgetClass)&xmRowColumnClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateScale", XmCreateScale,
     (WidgetClass)&xmScaleClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateScrolledWindow", XmCreateScrolledWindow,
     (WidgetClass)&xmScrolledWindowClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateScrollBar", XmCreateScrollBar,
     (WidgetClass)&xmScrollBarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSelectionBox", XmCreateSelectionBox,
     (WidgetClass)&xmSelectionBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSelectionDialog", XmCreateSelectionDialog,
     (WidgetClass)&xmSelectionBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePromptDialog", XmCreatePromptDialog,
     (WidgetClass)&xmSelectionBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSeparator", XmCreateSeparator,
     (WidgetClass)&xmSeparatorClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSeparatorGadget", XmCreateSeparatorGadget,
     (WidgetClass)&xmSeparatorGadgetClassRec);
 
  MrmRegisterClass
    (0, NULL, "XmCreateTabBox", XmCreateTabBox,
     (WidgetClass)&xmTabBoxClassRec);
  
  MrmRegisterClass
    (0, NULL, "XmCreateTabStack", XmCreateTabStack,
     (WidgetClass)&xmTabStackClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateText", XmCreateText,
     (WidgetClass)&xmTextClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateTextField", XmCreateTextField,
     (WidgetClass)&xmTextFieldClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateScrolledText", XmCreateScrolledText,
     (WidgetClass)&xmTextClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateToggleButton", XmCreateToggleButton,
     (WidgetClass)&xmToggleButtonClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateToggleButtonGadget", XmCreateToggleButtonGadget,
     (WidgetClass)&xmToggleButtonGadgetClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateTree", XmCreateTree,
     (WidgetClass)&xmTreeClassRec);
  
    MrmRegisterClass
    (0, NULL, "XmCreatePaned", XmCreatePaned,
     (WidgetClass)&xmPanedClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePanedWindow", XmCreatePanedWindow,
     (WidgetClass)&xmPanedWindowClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateComboBox", XmCreateComboBox,
     (WidgetClass)&xmComboBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateContainer", XmCreateContainer,
     (WidgetClass)&xmContainerClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateNotebook", XmCreateNotebook,
     (WidgetClass)&xmNotebookClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSpinBox", XmCreateSpinBox,
     (WidgetClass)&xmSpinBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSimpleSpinBox", XmCreateSimpleSpinBox,
     (WidgetClass)&xmSimpleSpinBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateIconGadget", XmCreateIconGadget,
     (WidgetClass)&xmIconGadgetClassRec);

  MrmRegisterClassWithCleanup
    (0, NULL, "_XmCreateRenderTable", _XmCreateRenderTable,
     (WidgetClass)NULL, FreeRenderTable);

  MrmRegisterClassWithCleanup
    (0, NULL, "_XmCreateRendition", _XmCreateRendition,
     (WidgetClass)NULL, FreeRendition);

  MrmRegisterClass
    (0, NULL, "_XmCreateTabList", _XmCreateTabList,
     (WidgetClass)NULL);

  MrmRegisterClass
    (0, NULL, "_XmCreateTab", _XmCreateTab,
     (WidgetClass)NULL);

  MrmRegisterClass
    (0, NULL, "XmCreateDropDown", XmCreateDropDown,
     (WidgetClass)&xmDropDownClassRec);  

  /* CK Core Motif ABI 9 additive widgets and layout managers. */
  MrmRegisterClass
    (0, NULL, "XmCreateAutoSuggestBox", XmCreateAutoSuggestBox,
     (WidgetClass)&xmAutoSuggestBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateAvatar", XmCreateAvatar,
     (WidgetClass)&xmAvatarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateBadge", XmCreateBadge,
     (WidgetClass)&xmBadgeClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateBreadcrumbBar", XmCreateBreadcrumbBar,
     (WidgetClass)&xmBreadcrumbBarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateCalendar", XmCreateCalendar,
     (WidgetClass)&xmCalendarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateChip", XmCreateChip,
     (WidgetClass)&xmChipClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateColorPicker", XmCreateColorPicker,
     (WidgetClass)&xmColorPickerClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateCommandPalette", XmCreateCommandPalette,
     (WidgetClass)&xmCommandPaletteClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDataGrid", XmCreateDataGrid,
     (WidgetClass)&xmDataGridClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDatePicker", XmCreateDatePicker,
     (WidgetClass)&xmDatePickerClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDisclosure", XmCreateDisclosure,
     (WidgetClass)&xmDisclosureClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDivider", XmCreateDivider,
     (WidgetClass)&xmDividerClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDockLayout", XmCreateDockLayout,
     (WidgetClass)&xmDockLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateDropHighlight", XmCreateDropHighlight,
     (WidgetClass)&xmDropHighlightClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateEmptyState", XmCreateEmptyState,
     (WidgetClass)&xmEmptyStateClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateFlexLayout", XmCreateFlexLayout,
     (WidgetClass)&xmFlexLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateFlowLayout", XmCreateFlowLayout,
     (WidgetClass)&xmFlexLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateFlyout", XmCreateFlyout,
     (WidgetClass)&xmFlyoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateFormSection", XmCreateFormSection,
     (WidgetClass)&xmFormSectionClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateGridLayout", XmCreateGridLayout,
     (WidgetClass)&xmGridLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateHeaderBar", XmCreateHeaderBar,
     (WidgetClass)&xmHeaderBarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateIconLabel", XmCreateIconLabel,
     (WidgetClass)&xmIconLabelClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateInfoBar", XmCreateInfoBar,
     (WidgetClass)&xmInfoBarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateLabeledScale", XmCreateLabeledScale,
     (WidgetClass)&xmLabeledScaleClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateLink", XmCreateLink,
     (WidgetClass)&xmLinkClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateNumberBox", XmCreateNumberBox,
     (WidgetClass)&xmNumberBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateOverlayLayout", XmCreateOverlayLayout,
     (WidgetClass)&xmOverlayLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateProgressBar", XmCreateProgressBar,
     (WidgetClass)&xmProgressBarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateProgressRing", XmCreateProgressRing,
     (WidgetClass)&xmProgressRingClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreatePrompt", XmCreatePrompt,
     (WidgetClass)&xmPromptClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateRatingControl", XmCreateRatingControl,
     (WidgetClass)&xmRatingControlClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateRowActions", XmCreateRowActions,
     (WidgetClass)&xmRowActionsClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSearchBox", XmCreateSearchBox,
     (WidgetClass)&xmSearchBoxClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSegmentedControl", XmCreateSegmentedControl,
     (WidgetClass)&xmSegmentedControlClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSidebar", XmCreateSidebar,
     (WidgetClass)&xmSidebarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSkeleton", XmCreateSkeleton,
     (WidgetClass)&xmSkeletonClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSpinner", XmCreateSpinner,
     (WidgetClass)&xmSpinnerClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateSplitLayout", XmCreateSplitLayout,
     (WidgetClass)&xmSplitLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateStackLayout", XmCreateStackLayout,
     (WidgetClass)&xmStackLayoutClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateStatusBar", XmCreateStatusBar,
     (WidgetClass)&xmStatusBarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateStepper", XmCreateStepper,
     (WidgetClass)&xmStepperClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateTeachingTip", XmCreateTeachingTip,
     (WidgetClass)&xmTeachingTipClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateTimePicker", XmCreateTimePicker,
     (WidgetClass)&xmTimePickerClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateToast", XmCreateToast,
     (WidgetClass)&xmToastClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateToggleSwitch", XmCreateToggleSwitch,
     (WidgetClass)&xmToggleSwitchClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateToolbar", XmCreateToolbar,
     (WidgetClass)&xmToolbarClassRec);

  MrmRegisterClass
    (0, NULL, "XmCreateTreeView", XmCreateTreeView,
     (WidgetClass)&xmTreeViewClassRec);

  /*
   * Initialization complete
   */
  urm__initialize_complete = TRUE ;
  _MrmProcessUnlock();

}
