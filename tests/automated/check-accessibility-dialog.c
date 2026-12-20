/* SPDX-License-Identifier: LGPL-2.0-or-later */
#include <Xm/Accessible.h>
#include <Xm/MessageB.h>
#include <Xm/Xm.h>
#include <Xm/XmP.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, \
                                #condition); return 1; } \
    ++checks; \
} while (0)

static unsigned long checks;

typedef Widget (*DialogConstructor)(Widget, char *, ArgList, Cardinal);

static const struct {
    const char *name;
    const char *message;
    DialogConstructor construct;
} dialog_cases[] = {
    {"errorDialog", "An error needs your attention.", XmCreateErrorDialog},
    {"informationDialog", "Here is some information.", XmCreateInformationDialog},
    {"questionDialog", "Would you like to continue?", XmCreateQuestionDialog},
    {"warningDialog", "Please check this warning.", XmCreateWarningDialog},
    {"workingDialog", "The operation is in progress.", XmCreateWorkingDialog}
};

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, dialog, message, ok;
    XmAccessibility *accessibility;
    XmAccessibleInfo info = {0};
    XmAccessibleId dialog_id, message_id, ok_id;
    size_t i;

    setlocale(LC_ALL, "C.UTF-8");
    XtSetLanguageProc(NULL, NULL, NULL);
    shell = XtVaAppInitialize(&app, "AccessibilityDialogRegression", NULL, 0,
                              &argc, argv, NULL, NULL);
    XtRealizeWidget(shell);

    accessibility = XmAccessibilityCreate(shell, "AccessibilityDialogRegression");
    CHECK(accessibility != NULL);
    CHECK(XmAccessibilityAttachShell(accessibility, shell));
    for (i = 0; i < XtNumber(dialog_cases); ++i) {
        XmString title = XmStringCreateLocalized((char *)dialog_cases[i].name);
        XmString value = XmStringCreateLocalized((char *)dialog_cases[i].message);
        XmAccessibleId dialog_shell_id;
        dialog = dialog_cases[i].construct(shell, (char *)dialog_cases[i].name, NULL, 0);
        XtVaSetValues(dialog, XmNdialogTitle, title, XmNmessageString, value,
                      XmNdialogStyle, XmDIALOG_PRIMARY_APPLICATION_MODAL, NULL);
        XmStringFree(title);
        XmStringFree(value);
        XtManageChild(dialog);
        XmAccessibilityRefresh(accessibility);
        dialog_shell_id = XmAccessibilityWidget(accessibility, XtParent(dialog));
        dialog_id = XmAccessibilityWidget(accessibility, dialog);
        message = XmMessageBoxGetChild(dialog, XmDIALOG_MESSAGE_LABEL);
        ok = XmMessageBoxGetChild(dialog, XmDIALOG_OK_BUTTON);
        message_id = XmAccessibilityWidget(accessibility, message);
        ok_id = XmAccessibilityWidget(accessibility, ok);
        CHECK(dialog_shell_id != XmACCESSIBLE_NONE &&
              dialog_id != XmACCESSIBLE_NONE && message_id != XmACCESSIBLE_NONE &&
              ok_id != XmACCESSIBLE_NONE);
        CHECK(XmAccessibilityQuery(accessibility, dialog_shell_id, &info));
        CHECK(info.role == XmACCESSIBLE_DIALOG &&
              (info.states & XmACCESSIBLE_STATE(16)) != 0 &&
              info.name != NULL && strcmp(info.name, dialog_cases[i].name) == 0);
        XmAccessibleInfoClear(&info);
        CHECK(XmAccessibilityQuery(accessibility, dialog_id, &info));
        CHECK(info.role == XmACCESSIBLE_PANEL);
        XmAccessibleInfoClear(&info);
        CHECK(XmAccessibilityQuery(accessibility, message_id, &info));
        CHECK(info.role == XmACCESSIBLE_LABEL && info.name != NULL &&
              strcmp(info.name, dialog_cases[i].message) == 0);
        XmAccessibleInfoClear(&info);
        CHECK(XmAccessibilityQuery(accessibility, ok_id, &info));
        CHECK(info.role == XmACCESSIBLE_BUTTON && info.action_count >= 1);
        XmAccessibleInfoClear(&info);
        CHECK(XmAccessibilityAction(accessibility, ok_id, 0));
        CHECK(!XtIsManaged(dialog));
        XtDestroyWidget(dialog);
    }

    /* Multi-segment/custom-tag non-ASCII XmNdialogTitle must not collapse to ""
     * when XmeSetWMShellTitle encodes XtNtitle as COMPOUND_TEXT. */
    {
        XmString part1 = XmStringCreate("Confirmer ", "hdr");
        XmString part2 = XmStringCreateLocalized("— é 中");
        XmString multi = XmStringConcat(part1, part2);
        XmString msg = XmStringCreateLocalized("Vérifier les détails.");
        XmAccessibleId shell_id, dialog_shell_id;
        XmStringFree(part1);
        XmStringFree(part2);

        XmeSetWMShellTitle(multi, shell);
        shell_id = XmAccessibilityWidget(accessibility, shell);
        CHECK(shell_id != XmACCESSIBLE_NONE);
        CHECK(XmAccessibilityQuery(accessibility, shell_id, &info));
        CHECK(info.role == XmACCESSIBLE_FRAME && info.name != NULL &&
              strcmp(info.name, "Confirmer — é 中") == 0);
        XmAccessibleInfoClear(&info);

        dialog = XmCreateInformationDialog(shell, "multiTitleDialog", NULL, 0);
        XtVaSetValues(dialog, XmNdialogTitle, multi, XmNmessageString, msg,
                      XmNdialogStyle, XmDIALOG_PRIMARY_APPLICATION_MODAL, NULL);
        XmStringFree(multi);
        XmStringFree(msg);
        XtManageChild(dialog);
        XmAccessibilityRefresh(accessibility);
        dialog_shell_id = XmAccessibilityWidget(accessibility, XtParent(dialog));
        CHECK(dialog_shell_id != XmACCESSIBLE_NONE);
        CHECK(XmAccessibilityQuery(accessibility, dialog_shell_id, &info));
        CHECK(info.role == XmACCESSIBLE_DIALOG &&
              (info.states & XmACCESSIBLE_STATE(16)) != 0 &&
              info.name != NULL &&
              strcmp(info.name, "Confirmer — é 中") == 0);
        XmAccessibleInfoClear(&info);
        XtUnmanageChild(dialog);
        CHECK(XmAccessibilityQuery(accessibility, dialog_shell_id, &info));
        CHECK(info.role == XmACCESSIBLE_DIALOG &&
              (info.states & XmACCESSIBLE_STATE(16)) == 0 &&
              info.name != NULL &&
              strcmp(info.name, "Confirmer — é 中") == 0);
        XmAccessibleInfoClear(&info);
        XtDestroyWidget(dialog);
    }

    XmAccessibilityDestroy(accessibility);
    XtDestroyWidget(shell);
    XtDestroyApplicationContext(app);
    printf("PASS accessibility dialog role/name/action journey: %lu checks\n", checks);
    return 0;
}
