"""在 Linux x86-64 上构建 Eight Flow 的 Windows x64 程序。

用法：python3 build.py
依赖：GCC、libLLVM-19.so、支持 i386pep 的 GNU ld。
产物与脚本放在同一目录：eight.s、eight.obj、EightFlow.exe。
"""

import ctypes
import re
import subprocess
import sys
from contextlib import ExitStack
from pathlib import Path


# ── 项目配置 ──────────────────────────────────────────────────────────

PROJECT_DIR = Path(__file__).resolve().parent
SOURCE = PROJECT_DIR / "eight.c"
ASSEMBLY = PROJECT_DIR / "eight.s"
OBJECT = PROJECT_DIR / "eight.obj"
EXECUTABLE = PROJECT_DIR / "EightFlow.exe"

WINDOWS_LIBRARIES = ("kernel32", "user32", "gdi32")
TARGET_TRIPLE = b"x86_64-pc-windows-msvc"

GCC_FLAGS = (
    "-S",                         # 只生成汇编，由 LLVM 负责生成 Windows 目标文件
    "-Os",
    "-Wall",
    "-mabi=ms",                   # 使用 Windows x64 调用约定
    "-mno-red-zone",
    "-fshort-wchar",              # 匹配 Win32 的 16 位宽字符
    "-fno-asynchronous-unwind-tables",
    "-fno-stack-protector",
    "-fno-builtin",
    "-fno-ident",
    "-fno-jump-tables",
    "-fno-reorder-blocks-and-partition",
)


# ── 第一步：编译 C 源码并转换汇编指令 ────────────────────────────────

def compile_source() -> str:
    """通过标准输出取得 GCC 汇编，不依赖调用者的工作目录。"""
    command = ["gcc", *GCC_FLAGS, SOURCE.name, "-o", "-"]
    return subprocess.check_output(command, cwd=PROJECT_DIR, encoding="utf-8")


def convert_assembly(text: str) -> str:
    """将本项目使用的 ELF 汇编伪指令改写为 Windows COFF 形式。"""
    # 去掉 Windows 汇编器不使用的 ELF 元信息。
    text = re.sub(
        r"^\s*\.(type|size|file|section\s+\.note).*$",
        "",
        text,
        flags=re.MULTILINE,
    )
    text = re.sub(r"\.section\s+\.rodata.*", '.section .rdata,"dr"', text)
    text = text.replace("@PLT", "").replace(".local\t", ".globl\t")

    # 未初始化的全局变量在 .bss 中分配，沿用原构建的 16 字节对齐。
    return re.sub(
        r"\.comm\s+(\w+),(\d+),\d+",
        r".bss\n.balign 16\n\1: .zero \2\n.text",
        text,
    )


# ── 第二步：从 .def 文件生成 Windows DLL 导入表 ──────────────────────

def read_exports(library: str) -> list[str]:
    """解析项目的简化格式：LIBRARY xxx.dll、EXPORTS、函数名列表。"""
    path = PROJECT_DIR / f"{library}.def"
    tokens = path.read_text(encoding="utf-8-sig").split()
    if tokens[:3] != ["LIBRARY", f"{library}.dll", "EXPORTS"]:
        raise ValueError(f"{path.name} 的 LIBRARY 或 EXPORTS 声明不正确")

    functions = tokens[3:]
    for name in functions:
        if not re.fullmatch(r"[A-Za-z_]\w*", name, re.ASCII):
            raise ValueError(f"{path.name} 中的函数名无效：{name!r}")
    return functions


def import_descriptor(library: str) -> str:
    """每个 DLL 用一条描述符关联库名、导入查找表和导入地址表。"""
    return f"""
.section .idata$2,"dw"
.rva ilt{library}
.long 0,0
.rva dll{library},iat{library}
.section .idata$6,"dw"
dll{library}: .asciz "{library}.dll"
"""


def import_table(library: str, functions: list[str], section: int, label: str) -> str:
    """查找表和地址表均使用 8 字节表项，并以全零表项结尾。"""
    lines = [
        f'.section .idata${section},"dw"',
        ".balign 8",
        f"{label}{library}:",
    ]
    for name in functions:
        lines.append(f"ptr{section}{name}: .rva hint{name}")
        lines.append(".long 0")
    lines.append(".quad 0")
    return "\n".join(lines) + "\n"


def import_stub(name: str) -> str:
    """声明导入函数名，并通过加载器填写的地址表跳转到该函数。"""
    return f""".section .idata$6,"dw"
.balign 2
hint{name}: .short 0
.asciz "{name}"
.text
{name}: jmp *ptr5{name}(%rip)
"""


def build_imports() -> str:
    blocks = []
    for library in WINDOWS_LIBRARIES:
        functions = read_exports(library)
        if not functions:
            continue

        blocks.append(import_descriptor(library))
        blocks.append(import_table(library, functions, section=4, label="ilt"))
        blocks.append(import_table(library, functions, section=5, label="iat"))
        blocks.extend(import_stub(name) for name in functions)
    return "".join(blocks)


# ── 第三步：通过 LLVM 的 C 接口生成 COFF 目标文件 ───────────────────

class LlvmAssembler:
    """把 ctypes 调用、错误消息和 LLVM 资源管理限制在此类中。"""

    OPT_DEFAULT = 2
    RELOC_DEFAULT = 0
    CODE_MODEL_DEFAULT = 0
    OBJECT_FILE = 1

    def __init__(self) -> None:
        self.lib = ctypes.CDLL("libLLVM-19.so")
        self._bind_api()

    def _bind_api(self) -> None:
        """显式声明参数与返回类型，防止 64 位指针被当作普通整数截断。"""
        ptr = ctypes.c_void_p
        string = ctypes.c_char_p
        integer = ctypes.c_int
        error_out = ctypes.POINTER(string)

        def bind(name, result_type, *argument_types):
            function = getattr(self.lib, "LLVM" + name)
            function.restype = result_type
            function.argtypes = argument_types
            return function

        for suffix in ("TargetInfo", "Target", "TargetMC", "AsmPrinter", "AsmParser"):
            initialize = bind("InitializeX86" + suffix, None)
            initialize()

        self.find_target = bind(
            "GetTargetFromTriple", integer, string, ctypes.POINTER(ptr), error_out
        )
        self.create_machine = bind(
            "CreateTargetMachine", ptr, ptr, string, string, string, integer, integer, integer
        )
        self.create_module = bind("ModuleCreateWithName", ptr, string)
        self.set_target = bind("SetTarget", None, ptr, string)
        self.set_assembly = bind("SetModuleInlineAsm2", None, ptr, string, ctypes.c_size_t)
        self.emit_file = bind(
            "TargetMachineEmitToFile", integer, ptr, ptr, string, integer, error_out
        )
        self.dispose_message = bind("DisposeMessage", None, string)
        self.dispose_module = bind("DisposeModule", None, ptr)
        self.dispose_machine = bind("DisposeTargetMachine", None, ptr)

    def _check(self, status: int, error: ctypes.c_char_p) -> None:
        if status == 0:
            return
        if not error.value:
            raise RuntimeError("LLVM 未返回错误详情")
        try:
            raise RuntimeError(error.value.decode("utf-8", errors="replace"))
        finally:
            self.dispose_message(error)

    def _windows_machine(self):
        target = ctypes.c_void_p()
        error = ctypes.c_char_p()
        status = self.find_target(TARGET_TRIPLE, ctypes.byref(target), ctypes.byref(error))
        self._check(status, error)

        machine = self.create_machine(
            target, TARGET_TRIPLE, b"generic", b"",
            self.OPT_DEFAULT, self.RELOC_DEFAULT, self.CODE_MODEL_DEFAULT,
        )
        if not machine:
            raise RuntimeError("LLVM 无法创建 Windows x64 目标机器")
        return machine

    def assemble(self, assembly: str, output: Path) -> None:
        with ExitStack() as resources:
            machine = self._windows_machine()
            resources.callback(self.dispose_machine, machine)

            module = self.create_module(b"eight")
            if not module:
                raise RuntimeError("LLVM 无法创建汇编模块")
            resources.callback(self.dispose_module, module)

            data = assembly.encode("utf-8")
            self.set_target(module, TARGET_TRIPLE)
            self.set_assembly(module, data, len(data))

            error = ctypes.c_char_p()
            status = self.emit_file(
                machine, module, bytes(output), self.OBJECT_FILE, ctypes.byref(error)
            )
            self._check(status, error)


# ── 第四步：链接 Windows 图形程序 ─────────────────────────────────────

def link_executable() -> None:
    command = [
        "ld", "-mi386pep",
        "--subsystem", "windows",
        "-e", "start",             # 入口定义在 src/windows.inc
        "-o", EXECUTABLE.name,
        OBJECT.name,
    ]
    subprocess.run(command, cwd=PROJECT_DIR, check=True)


def main() -> None:
    print("[1/4] 编译 eight.c", flush=True)
    assembly = convert_assembly(compile_source())

    print("[2/4] 生成 Windows 导入表和 eight.s", flush=True)
    assembly += build_imports()
    ASSEMBLY.write_text(assembly, encoding="utf-8")

    print("[3/4] 汇编 eight.obj", flush=True)
    LlvmAssembler().assemble(assembly, OBJECT)

    print("[4/4] 链接 EightFlow.exe", flush=True)
    link_executable()
    print(f"构建完成：{EXECUTABLE}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
        print(f"构建失败：{exc}", file=sys.stderr)
        sys.exit(1)
