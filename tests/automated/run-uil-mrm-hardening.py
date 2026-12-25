#!/usr/bin/env python3
"""Run runtime regressions for 2.4.1 UIL/Mrm hardening fixes against an installed prefix."""
from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import time


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_step(output: Path, env: dict[str, str], receipt: dict, name: str,
             cmd: list[str], timeout: int = 180) -> str:
    log = output / f"{name}.log"
    began = time.monotonic()
    proc = subprocess.run(cmd, cwd=output, env=env, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          timeout=timeout)
    log.write_text(proc.stdout)
    receipt["steps"].append({
        "name": name,
        "command": cmd,
        "exit": proc.returncode,
        "seconds": round(time.monotonic() - began, 3),
        "log": str(log),
    })
    if proc.returncode != 0:
        print(proc.stdout, end="")
        raise SystemExit(proc.returncode)
    return proc.stdout


def build_internal_diag_unit(root: Path, output: Path) -> Path:
    """Extract production diag_handler + diag_issue_internal_error and verify
    non-debug builds preserve error_text instead of dropping it to d_submit_spr."""
    diags = (root / "clients/uil/UilDiags.c").read_text(encoding="utf-8")
    defi = (root / "clients/uil/UilDefI.h").read_text(encoding="utf-8")
    assert_start = defi.index("#define _assert(")
    assert_end = defi.index("\n\n", assert_start)
    assert_macro = defi[assert_start:assert_end]

    fn_start = diags.index("void\tdiag_handler(")
    fn_end = diags.index("/*\n**++\n**  FUNCTIONAL DESCRIPTION:\n**\n**      this routine emits", fn_start)
    prod_funcs = diags[fn_start:fn_end]

    src = f"""
#include <assert.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define debug_version 0
#define FALSE 0
#define TRUE 1
#define uil_k_error_status 3
#define uil_k_max_status 4
#define d_bug_check 5
#define d_submit_spr 30
#define diag_k_no_source NULL
#define diag_k_no_column (-1)

static int Uil_message_count[uil_k_max_status + 1];
static int uil_az_error_env_valid = 0;
static jmp_buf uil_az_error_env_block;

static int last_msg_num = -1;
static char last_detail[256];

void diag_issue_internal_error(char *error_text);

static void diag_issue_diagnostic(int d_message_number, void *src, int col, ...)
{{
    va_list ap;
    (void)src;
    (void)col;
    last_msg_num = d_message_number;
    last_detail[0] = '\\0';
    if (d_message_number == d_bug_check) {{
        const char *s;
        va_start(ap, col);
        s = va_arg(ap, const char *);
        va_end(ap);
        if (s != NULL)
            snprintf(last_detail, sizeof(last_detail), "%s", s);
    }}
}}

{assert_macro}

{prod_funcs}

int main(void)
{{
    /* 1. Non-debug _assert preserves message text via d_bug_check. */
    memset(Uil_message_count, 0, sizeof(Uil_message_count));
    last_msg_num = -1;
    last_detail[0] = '\\0';
    _assert(FALSE, "unknown class");
    assert(last_msg_num == d_bug_check);
    assert(strcmp(last_detail, "unknown class") == 0);

    /* 2. Non-debug diag_handler preserves signal description. */
    last_msg_num = -1;
    last_detail[0] = '\\0';
    diag_handler(SIGBUS);
    assert(last_msg_num == d_bug_check);
    assert(strcmp(last_detail, "Access Violation") == 0);

    last_msg_num = -1;
    last_detail[0] = '\\0';
    diag_handler(SIGFPE);
    assert(last_msg_num == d_bug_check);
    assert(strcmp(last_detail, "Overflow") == 0);

    /* 3. NULL or empty error_text falls back to d_submit_spr. */
    last_msg_num = -1;
    diag_issue_internal_error(NULL);
    assert(last_msg_num == d_submit_spr);

    last_msg_num = -1;
    diag_issue_internal_error("");
    assert(last_msg_num == d_submit_spr);

    /* 4. Prior user errors route through d_submit_spr (remapped to d_prev_error). */
    Uil_message_count[uil_k_error_status] = 2;
    last_msg_num = -1;
    diag_issue_internal_error("cascading failure");
    assert(last_msg_num == d_submit_spr);

    puts("PASS non-debug UIL internal-error diagnostics");
    return 0;
}}
"""
    unit_c = output / "check-uil-internal-diags.c"
    unit_c.write_text(src, encoding="utf-8")
    return unit_c


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--valgrind", action="store_true",
                        help="require valgrind check on uil .uid generation")
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    output = args.out.resolve()
    if output.exists() or output.is_relative_to(prefix) or prefix.is_relative_to(output):
        parser.error("--out must be a fresh directory separate from --prefix")
    output.mkdir(parents=True)
    (output / "tmp").mkdir()

    root = Path(__file__).resolve().parents[2]
    test_c = root / "tests/automated/check-uil-mrm-hardening.c"
    additive_uil = root / "tests/automated/additive-widgets.uil"
    uil_bin = prefix / "bin/uil"

    system = platform.system()
    locale_name = "C" if system == "Darwin" else "C.UTF-8"
    env = dict(os.environ, TMPDIR=str(output / "tmp"), LC_ALL=locale_name)
    lib_dir = str(prefix / "lib")
    if system == "Darwin":
        env["DYLD_LIBRARY_PATH"] = lib_dir
    else:
        env["LD_LIBRARY_PATH"] = lib_dir

    cc_cmd = shlex.split(args.cc)
    if not cc_cmd:
        parser.error("--cc must not be empty")

    x11_flags: list[str] = []
    if system == "Darwin":
        for inc in ("/opt/X11/include", "/opt/homebrew/include"):
            if Path(inc).is_dir():
                x11_flags.append(f"-I{inc}")
        for lib in ("/opt/X11/lib", "/opt/homebrew/lib"):
            if Path(lib).is_dir():
                x11_flags.append(f"-L{lib}")

    receipt = {
        "started_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "prefix": str(prefix),
        "output": str(output),
        "source_sha256": sha256(test_c),
        "steps": [],
        "success": False,
    }

    try:
        # 1. Compile and run OBJECTS= signed-char + Mrm heap-canary test with -fsigned-char
        binary = output / "check-uil-mrm-hardening"
        flags = [
            *cc_cmd, "-std=c11", "-fsigned-char", "-Wall", "-Wextra", "-Werror",
            "-O2", "-g",
            f"-I{prefix / 'include'}",
            f"-L{lib_dir}",
            f"-Wl,-rpath,{lib_dir}",
            *x11_flags,
            str(test_c), "-lUil", "-lMrm", "-lXm", "-lXt", "-lX11",
            "-o", str(binary),
        ]
        run_step(output, env, receipt, "compile-hardening", flags)
        out = run_step(output, env, receipt, "run-hardening", [str(binary), str(output)])
        assert "PASS uil-mrm-hardening:" in out, out

        # 2. Compile and run non-debug internal-error diagnostic unit test
        diag_c = build_internal_diag_unit(root, output)
        diag_bin = output / "check-uil-internal-diags"
        run_step(output, env, receipt, "compile-internal-diags",
                 [*cc_cmd, "-std=c11", "-Wall", "-Wextra", "-Werror",
                  str(diag_c), "-o", str(diag_bin)])
        diag_out = run_step(output, env, receipt, "run-internal-diags", [str(diag_bin)])
        assert "PASS non-debug UIL internal-error diagnostics" in diag_out, diag_out

        # 2b. Verify the actual linked non-debug libUil preserves error_text end-to-end
        diag_probe_uil = output / "diag_probe.uil"
        diag_probe_uil.write_text(
            "module diag_probe\n"
            "value\n"
            "  probe_val : 1;\n"
            "end module;\n",
            encoding="utf-8",
        )
        real_diag_c = output / "check-real-libuil-diag.c"
        real_diag_c.write_text(
            r"""
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif

#include <uil/UilDef.h>

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern void diag_issue_internal_error(char *error_text);

typedef void (*sig_handler_fn)(int);

static void
sentinel_signal_handler(int signo)
{
    (void)signo;
}

typedef struct {
    int calls;
    int severity;
    char message[512];
} message_capture_t;

typedef struct {
    char *probe_text;
    int calls;
} status_probe_t;

static Uil_continue_type
capture_message_cb(char *message_data,
                   int message_number,
                   int severity,
                   const char *msg_text,
                   const char *src_text,
                   const char *ptr_text,
                   const char *loc_text,
                   int *message_count)
{
    message_capture_t *cap = (message_capture_t *)(void *)message_data;
    (void)message_number;
    (void)src_text;
    (void)ptr_text;
    (void)loc_text;
    (void)message_count;
    if (cap != NULL) {
        cap->calls++;
        cap->severity = severity;
        if (msg_text != NULL)
            snprintf(cap->message, sizeof(cap->message), "%s", msg_text);
    }
    return Uil_k_continue;
}

static Uil_continue_type
trigger_status_cb(char *status_data,
                  int percent_complete,
                  int lines_processed,
                  const char *current_file,
                  int *message_count)
{
    status_probe_t *probe = (status_probe_t *)(void *)status_data;
    (void)percent_complete;
    (void)lines_processed;
    (void)current_file;
    (void)message_count;
    if (probe != NULL && probe->calls == 0) {
        probe->calls++;
        diag_issue_internal_error(probe->probe_text);
    }
    return Uil_k_continue;
}

static int
check_stderr_path(char *uil_path)
{
    int pfd[2];
    pid_t pid;
    char buf[4096];
    size_t used = 0;
    int wait_status = 0;

    fflush(NULL);
    if (pipe(pfd) != 0) {
        perror("pipe");
        return 2;
    }
    pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pfd[0]);
        close(pfd[1]);
        return 2;
    }
    if (pid == 0) {
        Uil_command_type cmd;
        Uil_compile_desc_type desc;
        Uil_status_type status;
        char probe_text[] = "real-libuil-root-cause-probe";
        status_probe_t probe = { probe_text, 0 };

        close(pfd[0]);
        if (dup2(pfd[1], STDERR_FILENO) < 0 || dup2(pfd[1], STDOUT_FILENO) < 0)
            _exit(2);
        if (pfd[1] != STDERR_FILENO && pfd[1] != STDOUT_FILENO)
            close(pfd[1]);

        memset(&cmd, 0, sizeof(cmd));
        memset(&desc, 0, sizeof(desc));
        cmd.source_file = uil_path;
        status = Uil(&cmd, &desc, NULL, NULL, trigger_status_cb, (char *)&probe);
        if (status != Uil_k_severe_status || probe.calls != 1 ||
            desc.message_count[Uil_k_severe_status] != 1U) {
            fprintf(stderr,
                    "FAIL(child): unexpected Uil() result status=%u calls=%d severe=%u\n",
                    (unsigned int)status, probe.calls,
                    desc.message_count[Uil_k_severe_status]);
            fflush(stderr);
            fflush(stdout);
            _exit(3);
        }
        fflush(stderr);
        fflush(stdout);
        _exit(0);
    }

    close(pfd[1]);
    for (;;) {
        ssize_t r;
        if (used + 1 < sizeof(buf)) {
            r = read(pfd[0], buf + used, sizeof(buf) - 1 - used);
            if (r > 0) {
                used += (size_t)r;
                continue;
            }
        } else {
            char drain[256];
            r = read(pfd[0], drain, sizeof(drain));
            if (r > 0)
                continue;
        }
        if (r < 0 && errno == EINTR)
            continue;
        if (r < 0) {
            perror("read");
            close(pfd[0]);
            while (waitpid(pid, &wait_status, 0) < 0 && errno == EINTR)
                ;
            return 2;
        }
        break;
    }
    buf[used] = '\0';
    close(pfd[0]);

    while (waitpid(pid, &wait_status, 0) < 0) {
        if (errno == EINTR)
            continue;
        perror("waitpid");
        return 2;
    }
    if (!WIFEXITED(wait_status) || WEXITSTATUS(wait_status) != 0) {
        fprintf(stderr,
                "FAIL: stderr probe child did not exit cleanly (wait_status=0x%x):\n%s\n",
                (unsigned int)wait_status, buf);
        return 1;
    }
    if (strstr(buf, "Internal error: real-libuil-root-cause-probe") == NULL ||
        strstr(buf, "submit defect report") != NULL) {
        fprintf(stderr,
                "FAIL: linked libUil stderr path did not preserve internal error_text:\n%s\n",
                buf);
        return 1;
    }
    return 0;
}

static int
check_callback_path(char *uil_path)
{
    Uil_command_type cmd;
    Uil_compile_desc_type desc;
    Uil_status_type status;
    message_capture_t cap;
    char probe_text[] = "real-libuil-cb-probe";
    status_probe_t probe = { probe_text, 0 };
    sig_handler_fn prev_fpe;
    sig_handler_fn after_fpe;
#ifdef SIGBUS
    sig_handler_fn prev_bus;
    sig_handler_fn after_bus;
#endif
#ifdef SIGSYS
    sig_handler_fn prev_sys;
    sig_handler_fn after_sys;
#endif

    memset(&cmd, 0, sizeof(cmd));
    memset(&desc, 0, sizeof(desc));
    memset(&cap, 0, sizeof(cap));
    cmd.source_file = uil_path;

    prev_fpe = signal(SIGFPE, sentinel_signal_handler);
#ifdef SIGBUS
    prev_bus = signal(SIGBUS, sentinel_signal_handler);
#endif
#ifdef SIGSYS
    prev_sys = signal(SIGSYS, sentinel_signal_handler);
#endif

    status = Uil(&cmd, &desc,
                 capture_message_cb, (char *)&cap,
                 trigger_status_cb, (char *)&probe);

    after_fpe = (prev_fpe != SIG_ERR) ? signal(SIGFPE, prev_fpe) : SIG_ERR;
#ifdef SIGBUS
    after_bus = (prev_bus != SIG_ERR) ? signal(SIGBUS, prev_bus) : SIG_ERR;
#endif
#ifdef SIGSYS
    after_sys = (prev_sys != SIG_ERR) ? signal(SIGSYS, prev_sys) : SIG_ERR;
#endif

    if (prev_fpe != SIG_ERR && after_fpe != sentinel_signal_handler) {
        fprintf(stderr, "FAIL: Uil() longjmp unwind did not restore SIGFPE handler\n");
        return 1;
    }
#ifdef SIGBUS
    if (prev_bus != SIG_ERR && after_bus != sentinel_signal_handler) {
        fprintf(stderr, "FAIL: Uil() longjmp unwind did not restore SIGBUS handler\n");
        return 1;
    }
#endif
#ifdef SIGSYS
    if (prev_sys != SIG_ERR && after_sys != sentinel_signal_handler) {
        fprintf(stderr, "FAIL: Uil() longjmp unwind did not restore SIGSYS handler\n");
        return 1;
    }
#endif

    if (status != Uil_k_severe_status) {
        fprintf(stderr,
                "FAIL: callback path expected Uil_k_severe_status (%u), got %u\n",
                (unsigned int)Uil_k_severe_status, (unsigned int)status);
        return 1;
    }
    if (probe.calls != 1 || cap.calls != 1 ||
        cap.severity != Uil_k_severe_status ||
        desc.message_count[Uil_k_severe_status] != 1U) {
        fprintf(stderr,
                "FAIL: callback path counts mismatch (probe=%d msg=%d sev=%d severe=%u)\n",
                probe.calls, cap.calls, cap.severity,
                desc.message_count[Uil_k_severe_status]);
        return 1;
    }
    if (strstr(cap.message, "Internal error: real-libuil-cb-probe") == NULL ||
        strstr(cap.message, "submit defect report") != NULL) {
        fprintf(stderr,
                "FAIL: linked libUil message_cb did not preserve internal error_text: %s\n",
                cap.message);
        return 1;
    }
    return 0;
}

int
main(int argc, char **argv)
{
    int rc;
    if (argc < 2) {
        fprintf(stderr, "usage: %s PROBE_UIL\n", argv[0]);
        return 2;
    }
    rc = check_callback_path(argv[1]);
    if (rc != 0)
        return rc;
    rc = check_stderr_path(argv[1]);
    if (rc != 0)
        return rc;
    puts("PASS linked libUil internal-error diagnostic");
    return 0;
}
""",
            encoding="utf-8",
        )
        real_diag_bin = output / "check-real-libuil-diag"
        run_step(output, env, receipt, "compile-real-libuil-diag",
                 [*cc_cmd, "-std=c11",
                  "-Wall", "-Wextra", "-Werror", "-O2",
                  f"-I{prefix / 'include'}", f"-L{lib_dir}", f"-Wl,-rpath,{lib_dir}",
                  *x11_flags,
                  str(real_diag_c), "-lUil", "-lMrm", "-lXm", "-lXt", "-lX11",
                  "-o", str(real_diag_bin)])
        real_diag_out = run_step(output, env, receipt, "run-real-libuil-diag",
                                 [str(real_diag_bin), str(diag_probe_uil)])
        assert "PASS linked libUil internal-error diagnostic" in real_diag_out, real_diag_out

        # 3. Valgrind checks on uil compiling additive-widgets.uil and objects_and_pool.uil -> .uid
        vg = shutil.which("valgrind")
        if args.valgrind and (not vg or system != "Linux"):
            raise RuntimeError("--valgrind requires valgrind on Linux")
        if vg and system == "Linux":
            uid_out = output / "valgrind-additive.uid"
            run_step(output, env, receipt, "valgrind-uil",
                     [vg, "--error-exitcode=1", "--track-origins=yes",
                      "--leak-check=no",
                      str(uil_bin), f"-I{prefix / 'include'}",
                      "-o", str(uid_out), str(additive_uil)])
            assert uid_out.is_file() and uid_out.stat().st_size > 0

            pool_uid = output / "valgrind-objects-and-pool.uid"
            run_step(output, env, receipt, "valgrind-uil-objects-and-pool",
                     [vg, "--error-exitcode=1", "--track-origins=yes",
                      "--leak-check=no",
                      str(uil_bin), f"-I{prefix / 'include'}",
                      "-o", str(pool_uid), str(output / "objects_and_pool.uil")])
            assert pool_uid.is_file() and pool_uid.stat().st_size > 0

        receipt["success"] = True
    finally:
        receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        (output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")

    print("PASS run-uil-mrm-hardening")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
