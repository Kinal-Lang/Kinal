// Apply options to instructions and functions before optimization or LTO.
// Clang reads existing LLVM IR without re-running its source frontend.
#ifndef KN_NATIVE_IR_OPTIONS_H
#define KN_NATIVE_IR_OPTIONS_H
#include <llvm-c/Core.h>
#include <llvm-c/TargetMachine.h>
#include <string.h>

static void kn_apply_ir_options(LLVMModuleRef module, const char *cpu, int fast_math)
{
    int native_cpu = cpu && !strcmp(cpu, "native");
    char *name = native_cpu ? LLVMGetHostCPUName() : NULL;
    char *features = native_cpu ? LLVMGetHostCPUFeatures() : NULL;
    // Some AArch64 hosts expose CPU features but report only "generic".
    // Preserve the resolved model in exported IR for an explicit native build.
    if (native_cpu) cpu = name && *name ? name : "generic";
    for (LLVMValueRef fn = LLVMGetFirstFunction(module); fn; fn = LLVMGetNextFunction(fn))
    {
        if (LLVMIsDeclaration(fn)) continue;
        if (cpu && *cpu && (native_cpu || strcmp(cpu, "generic")))
            LLVMAddTargetDependentFunctionAttr(fn, "target-cpu", cpu);
        if (features && *features)
            LLVMAddTargetDependentFunctionAttr(fn, "target-features", features);
        if (!fast_math) continue;
        for (LLVMBasicBlockRef block = LLVMGetFirstBasicBlock(fn); block; block = LLVMGetNextBasicBlock(block))
            for (LLVMValueRef op = LLVMGetFirstInstruction(block); op; op = LLVMGetNextInstruction(op))
            {
                switch (LLVMGetInstructionOpcode(op))
                {
                case LLVMFNeg: case LLVMFAdd: case LLVMFSub: case LLVMFMul:
                case LLVMFDiv: case LLVMFRem: case LLVMFCmp:
                    LLVMSetFastMathFlags(op, LLVMFastMathAll);
                    break;
                default: break;
                }
            }
    }
    if (name) LLVMDisposeMessage(name);
    if (features) LLVMDisposeMessage(features);
}
#endif
