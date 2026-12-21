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

#ifndef _XmAll_h
#define _XmAll_h

#include <Xm/Xm.h>
#include <Xm/ArrowB.h>
#include <Xm/ArrowBG.h>
#include <Xm/Appearance.h>
#include <Xm/AtomMgr.h>
#include <Xm/BulletinB.h>
#include <Xm/ButtonBox.h>
#include <Xm/CascadeB.h>
#include <Xm/CascadeBG.h>
#include <Xm/Column.h>
#include <Xm/ComboBox.h>
#include <Xm/Command.h>
#include <Xm/Completion.h>
#include <Xm/Container.h>
#include <Xm/CutPaste.h>
#include <Xm/DataF.h>
#include <Xm/DialogS.h>
#include <Xm/Display.h>
#include <Xm/DragC.h>
#include <Xm/DragDrop.h>
#include <Xm/DragIcon.h>
#include <Xm/DragOverS.h>
#include <Xm/DrawingA.h>
#include <Xm/DrawnB.h>
#include <Xm/DropSMgr.h>
#include <Xm/DropTrans.h>
#include <Xm/FileSB.h>
#include <Xm/Form.h>
#include <Xm/Frame.h>
#include <Xm/Gadget.h>
#include <Xm/GrabShell.h>
#include <Xm/IconFile.h>
#include <Xm/IconG.h>
#include <Xm/IconH.h>
#include <Xm/IconButton.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/List.h>
#include <Xm/MainW.h>
#include <Xm/Manager.h>
#include <Xm/MenuShell.h>
#include <Xm/MessageB.h>
#include <Xm/ColorPicker.h>
#include <Xm/ColorS.h>
#include <Xm/ComboBox2.h>
#include <Xm/Disclosure.h>
#include <Xm/FontS.h>
#include <Xm/Hierarchy.h>
#include <Xm/Ext18List.h>
#include <Xm/MultiList.h>
#include <Xm/IconBox.h>
#include <Xm/Outline.h>
#include <Xm/Tree.h>
#include <Xm/Flyout.h>
#include <Xm/TeachingTip.h>
#include <Xm/InfoBar.h>
#include <Xm/BreadcrumbBar.h>
#include <Xm/TreeView.h>
#include <Xm/Calendar.h>
#include <Xm/DatePicker.h>
#include <Xm/TimePicker.h>
#include <Xm/DataGrid.h>
#include <Xm/SegmentedControl.h>
#include <Xm/Chip.h>
#include <Xm/Badge.h>
#include <Xm/IconLabel.h>
#include <Xm/Divider.h>
#include <Xm/Avatar.h>
#include <Xm/Link.h>
#include <Xm/SearchBox.h>
#include <Xm/Prompt.h>
#include <Xm/FormSection.h>
#include <Xm/EmptyState.h>
#include <Xm/Toast.h>
#include <Xm/CommandPalette.h>
#include <Xm/Skeleton.h>
#include <Xm/RowActions.h>
#include <Xm/DropHighlight.h>
#include <Xm/StatusBar.h>
#include <Xm/Toolbar.h>
#include <Xm/Sidebar.h>
#include <Xm/HeaderBar.h>
#include <Xm/StackLayout.h>
#include <Xm/FlexLayout.h>
#include <Xm/GridLayout.h>
#include <Xm/OverlayLayout.h>
#include <Xm/SplitLayout.h>
#include <Xm/DockLayout.h>
#include <Xm/AutoSuggestBox.h>
#include <Xm/NumberBox.h>
#include <Xm/RatingControl.h>
#include <Xm/MwmUtil.h>
#include <Xm/Notebook.h>
#include <Xm/PanedW.h>
#include <Xm/Paned.h>
#include <Xm/Primitive.h>
#ifdef PRINTING_SUPPORTED
#include <Xm/Print.h>
#endif
#include <Xm/Protocols.h>
#include <Xm/PushB.h>
#include <Xm/ProgressBar.h>
#include <Xm/ProgressRing.h>
#include <Xm/PushBG.h>
#include <Xm/RepType.h>
#include <Xm/RowColumn.h>
#include <Xm/SSpinB.h>
#include <Xm/Scale.h>
#include <Xm/LabeledScale.h>
#include <Xm/Spinner.h>
#include <Xm/Stepper.h>
#include <Xm/Screen.h>
#include <Xm/ScrollBar.h>
#include <Xm/ScrolledW.h>
#include <Xm/SelectioB.h>
#include <Xm/SeparatoG.h>
#include <Xm/Separator.h>
#include <Xm/SpinB.h>
#include <Xm/TabBox.h>
#include <Xm/TabStack.h>
#include <Xm/Text.h>
#include <Xm/TextF.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleSwitch.h>
#include <Xm/ToggleBG.h>
#include <Xm/Transfer.h>
#include <Xm/TxtPropCv.h>
#include <Xm/VendorS.h>
#include <Xm/VirtKeys.h>
#include <Xm/XmIm.h>
#include <Xm/XmStrDefs.h>

#endif /* _XmAll_h */
 /* DON'T ADD STUFF AFTER THIS #endif */
