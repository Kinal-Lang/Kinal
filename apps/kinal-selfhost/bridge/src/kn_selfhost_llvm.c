#include "kn_selfhost_llvm.h"
#include "../../../kinal/include/kn/native_ir_options.h"

#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "llvm-c/Core.h"
#include "llvm-c/Analysis.h"
#include "llvm-c/BitWriter.h"
#include "llvm-c/IRReader.h"
#include "llvm-c/Linker.h"
#include "llvm-c/Error.h"
#include "llvm-c/Transforms/PassBuilder.h"
#include "llvm-c/Target.h"
#include "llvm-c/TargetMachine.h"

typedef struct KnShLlvmModule
{
    LLVMContextRef context;
    LLVMModuleRef module;
    LLVMBuilderRef builder;
    LLVMTargetMachineRef target_machine;
} KnShLlvmModule;

static _Thread_local char g_last_error[1024];
/* 0 = uninitialized, 1 = initializing, 2 = ready. */
static atomic_int g_target_state = ATOMIC_VAR_INIT(0);

static void clear_error(void)
{
    g_last_error[0] = 0;
}

static void set_error(const char *text)
{
    uint64_t i = 0;
    if (!text)
        text = "unknown LLVM bridge error";
    while (text[i] && i + 1 < (uint64_t)sizeof(g_last_error))
    {
        g_last_error[i] = text[i];
        i++;
    }
    g_last_error[i] = 0;
}

static char *copy_runtime_string(const char *text)
{
    uint64_t length = 0;
    char *copy;
    if (!text)
        text = "";
    while (text[length])
        length++;
    copy = (char *)malloc((size_t)length + 1u);
    if (!copy)
    {
        set_error("out of memory while copying an LLVM string");
        return 0;
    }
    for (uint64_t i = 0; i < length; i++)
        copy[i] = text[i];
    copy[length] = 0;
    return copy;
}

static void initialize_targets(void)
{
    int state = atomic_load_explicit(&g_target_state, memory_order_acquire);
    int expected = 0;
    if (state == 2)
        return;
    if (atomic_compare_exchange_strong_explicit(
            &g_target_state, &expected, 1,
            memory_order_acq_rel, memory_order_acquire))
    {
        /* Kinal supports X86 and AArch64. "All" follows the build host's LLVM
         * headers and can reference optional targets absent from the frozen
         * stage0 library (for example SPIR-V/Xtensa in Linux LLVM packages). */
        LLVMInitializeX86TargetInfo();
        LLVMInitializeX86Target();
        LLVMInitializeX86TargetMC();
        LLVMInitializeX86AsmPrinter();
        LLVMInitializeAArch64TargetInfo();
        LLVMInitializeAArch64Target();
        LLVMInitializeAArch64TargetMC();
        LLVMInitializeAArch64AsmPrinter();
        atomic_store_explicit(&g_target_state, 2, memory_order_release);
        return;
    }
    do
    {
        state = atomic_load_explicit(&g_target_state, memory_order_acquire);
    } while (state == 1);
}

int kn_sh_llvm_version_major(void)
{
    unsigned major = 0;
    LLVMGetVersion(&major, 0, 0);
    return (int)major;
}

void *kn_sh_llvm_module_create(const char *name)
{
    KnShLlvmModule *state;
    clear_error();
    state = (KnShLlvmModule *)calloc(1u, sizeof(KnShLlvmModule));
    if (!state)
    {
        set_error("out of memory while creating an LLVM module");
        return 0;
    }
    state->context = LLVMContextCreate();
    if (!state->context)
    {
        free(state);
        set_error("LLVMContextCreate failed");
        return 0;
    }
    state->module = LLVMModuleCreateWithNameInContext(
        name && name[0] ? name : "kinal.selfhost", state->context);
    if (!state->module)
    {
        LLVMContextDispose(state->context);
        free(state);
        set_error("LLVMModuleCreateWithNameInContext failed");
        return 0;
    }
    state->builder = LLVMCreateBuilderInContext(state->context);
    if (!state->builder)
    {
        LLVMDisposeModule(state->module);
        LLVMContextDispose(state->context);
        free(state);
        set_error("LLVMCreateBuilderInContext failed");
        return 0;
    }
    return state;
}

void kn_sh_llvm_discard_value_names(void *module_handle)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    if (state)
        LLVMContextSetDiscardValueNames(state->context, 1);
}

void kn_sh_llvm_module_dispose(void *module_handle)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    if (!state)
        return;
    if (state->builder)
        LLVMDisposeBuilder(state->builder);
    if (state->target_machine)
        LLVMDisposeTargetMachine(state->target_machine);
    if (state->module)
        LLVMDisposeModule(state->module);
    if (state->context)
        LLVMContextDispose(state->context);
    state->builder = 0;
    state->module = 0;
    state->context = 0;
    free(state);
}

int kn_sh_llvm_build_probe(void *module_handle, const char *function_name,
                           int return_value)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    LLVMTypeRef i32_type;
    LLVMTypeRef function_type;
    LLVMValueRef function;
    LLVMBasicBlockRef entry;
    clear_error();
    if (!state || !state->context || !state->module || !state->builder)
    {
        set_error("invalid LLVM module handle");
        return 0;
    }
    if (!function_name || !function_name[0])
        function_name = "kn_selfhost_probe";
    if (LLVMGetNamedFunction(state->module, function_name))
    {
        set_error("probe function already exists");
        return 0;
    }
    i32_type = LLVMInt32TypeInContext(state->context);
    function_type = LLVMFunctionType(i32_type, 0, 0, 0);
    function = LLVMAddFunction(state->module, function_name, function_type);
    entry = LLVMAppendBasicBlockInContext(state->context, function, "entry");
    LLVMPositionBuilderAtEnd(state->builder, entry);
    LLVMBuildRet(state->builder,
                 LLVMConstInt(i32_type, (unsigned long long)(unsigned int)return_value, 0));
    return 1;
}

char *kn_sh_llvm_module_ir(void *module_handle)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    char *message;
    char *copy;
    clear_error();
    if (!state || !state->module)
    {
        set_error("invalid LLVM module handle");
        return 0;
    }
    message = LLVMPrintModuleToString(state->module);
    if (!message)
    {
        set_error("LLVMPrintModuleToString failed");
        return 0;
    }
    copy = copy_runtime_string(message);
    LLVMDisposeMessage(message);
    return copy;
}

int kn_sh_llvm_has_uses(void *value)
{
    return value && LLVMGetFirstUse((LLVMValueRef)value) != NULL;
}

/* Remove supplied instrumentation only if it accounts for every call in the
 * function. An indirect call, inline assembly, invoke or callbr also blocks
 * removal. The caller decides which instrumentation is redundant in a leaf. */
void kn_sh_llvm_erase_isolated_calls(void *function, void **calls, int count)
{
    if (!function || !calls || count <= 0) return;
    int matched = 0;
    for (LLVMBasicBlockRef block = LLVMGetFirstBasicBlock((LLVMValueRef)function);
         block; block = LLVMGetNextBasicBlock(block)) {
        for (LLVMValueRef inst = LLVMGetFirstInstruction(block);
             inst; inst = LLVMGetNextInstruction(inst)) {
            LLVMOpcode op = LLVMGetInstructionOpcode(inst);
            if (op == LLVMInvoke || op == LLVMCallBr) return;
            if (op != LLVMCall) continue;
            int i = 0;
            while (i < count && calls[i] != inst) ++i;
            if (i == count || LLVMGetFirstUse(inst)) return;
            ++matched;
        }
    }
    if (matched != count) return;
    for (int i = 0; i < count; ++i)
        LLVMInstructionEraseFromParent((LLVMValueRef)calls[i]);
}

int kn_sh_llvm_write_ir(void *module_handle, const char *path)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    char *error = NULL;
    clear_error();
    if (!state || !state->module || !path || !*path) {
        set_error("invalid LLVM module or output path");
        return 0;
    }
    if (LLVMPrintModuleToFile(state->module, path, &error)) {
        set_error(error ? error : "could not write LLVM IR");
        if (error) LLVMDisposeMessage(error);
        return 0;
    }
    return 1;
}

int kn_sh_llvm_module_set_target(void *module_handle, const char *target_triple)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    char *default_triple = 0;
    const char *triple = target_triple;
    LLVMTargetRef target = 0;
    LLVMTargetMachineRef target_machine = 0;
    LLVMTargetDataRef target_data = 0;
    char *message = 0;
    int ok = 0;
    clear_error();
    if (!state || !state->module)
    {
        set_error("invalid LLVM module handle");
        return 0;
    }
    initialize_targets();
    if (!triple || !triple[0])
    {
        default_triple = LLVMGetDefaultTargetTriple();
        triple = default_triple;
    }
    if (!triple || !triple[0])
    {
        set_error("LLVM did not provide a target triple");
        goto cleanup;
    }
    if (LLVMGetTargetFromTriple(triple, &target, &message) != 0)
    {
        set_error(message ? message : "LLVMGetTargetFromTriple failed");
        goto cleanup;
    }
    target_machine = LLVMCreateTargetMachine(
        target, triple, "generic", "", LLVMCodeGenLevelDefault,
        LLVMRelocDefault, LLVMCodeModelDefault);
    if (!target_machine)
    {
        set_error("LLVMCreateTargetMachine failed");
        goto cleanup;
    }
    target_data = LLVMCreateTargetDataLayout(target_machine);
    if (!target_data)
    {
        set_error("LLVMCreateTargetDataLayout failed");
        goto cleanup;
    }
    LLVMSetTarget(state->module, triple);
    LLVMSetModuleDataLayout(state->module, target_data);
    if (state->target_machine)
        LLVMDisposeTargetMachine(state->target_machine);
    state->target_machine = target_machine;
    target_machine = 0;
    ok = 1;

cleanup:
    if (message)
        LLVMDisposeMessage(message);
    if (target_data)
        LLVMDisposeTargetData(target_data);
    if (target_machine)
        LLVMDisposeTargetMachine(target_machine);
    if (default_triple)
        LLVMDisposeMessage(default_triple);
    return ok;
}

static int emit_machine_file(void *module_handle, const char *target_triple,
                             const char *output_path, LLVMCodeGenFileType kind)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    char *message = 0;
    clear_error();
    if (!state || !state->module)
    {
        set_error("invalid LLVM module handle");
        return 0;
    }
    if (!output_path || !output_path[0])
    {
        set_error("machine output path is empty");
        return 0;
    }
    if (!state->target_machine || (target_triple && target_triple[0] &&
        strcmp(target_triple, LLVMGetTarget(state->module)) != 0))
    {
        if (!kn_sh_llvm_module_set_target(module_handle, target_triple))
            return 0;
    }
    int failed = LLVMTargetMachineEmitToFile(state->target_machine, state->module,
                                             (char *)output_path, kind, &message);
    if (failed)
        set_error(message ? message : "LLVMTargetMachineEmitToFile failed");
    if (message)
        LLVMDisposeMessage(message);
    return !failed;
}

int kn_sh_llvm_emit_object(void *module_handle, const char *target_triple,
                           const char *output_path)
{
    return emit_machine_file(module_handle, target_triple, output_path, LLVMObjectFile);
}

int kn_sh_llvm_emit_assembly(void *module_handle, const char *target_triple,
                             const char *output_path)
{
    return emit_machine_file(module_handle, target_triple, output_path, LLVMAssemblyFile);
}

const char *kn_sh_llvm_last_error(void)
{
    return g_last_error;
}

static KnShLlvmModule *module_state(void *module_handle)
{
    KnShLlvmModule *state = (KnShLlvmModule *)module_handle;
    return state && state->context && state->module && state->builder ? state : 0;
}

static const char *safe_name(const char *name)
{
    return name ? name : "";
}

void *kn_sh_llvm_type_void(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state ? LLVMVoidTypeInContext(state->context) : 0;
}

void *kn_sh_llvm_type_int(void *module_handle, int bits)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && bits > 0 ? LLVMIntTypeInContext(state->context, (unsigned)bits) : 0;
}

void *kn_sh_llvm_type_float(void *module_handle, int bits)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (!state)
        return 0;
    if (bits == 16) return LLVMHalfTypeInContext(state->context);
    if (bits == 32) return LLVMFloatTypeInContext(state->context);
    if (bits == 64) return LLVMDoubleTypeInContext(state->context);
    if (bits == 128) return LLVMFP128TypeInContext(state->context);
    return 0;
}

void *kn_sh_llvm_type_pointer(void *element_type)
{
    return element_type ? LLVMPointerType((LLVMTypeRef)element_type, 0) : 0;
}

void *kn_sh_llvm_type_named_struct(void *module_handle, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state ? LLVMStructCreateNamed(state->context, safe_name(name)) : 0;
}

void *kn_sh_llvm_type_literal_struct(void *module_handle, void *fields,
                                     int field_count, int packed)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (!state || field_count < 0 || (field_count > 0 && !fields))
        return 0;
    return LLVMStructTypeInContext(state->context, (LLVMTypeRef *)fields,
                                   (unsigned)field_count, packed);
}

int kn_sh_llvm_type_set_struct_body(void *struct_type, void *fields,
                                    int field_count, int packed)
{
    if (!struct_type || field_count < 0 || (field_count > 0 && !fields))
        return 0;
    LLVMStructSetBody((LLVMTypeRef)struct_type, (LLVMTypeRef *)fields,
                      (unsigned)field_count, packed);
    return 1;
}

void *kn_sh_llvm_type_function(void *return_type, void *parameters,
                               int parameter_count, int variadic)
{
    if (!return_type || parameter_count < 0 ||
        (parameter_count > 0 && !parameters))
        return 0;
    return LLVMFunctionType((LLVMTypeRef)return_type, (LLVMTypeRef *)parameters,
                            (unsigned)parameter_count, variadic);
}

void *kn_sh_llvm_type_array(void *element_type, int count)
{
    return element_type && count >= 0 ?
        LLVMArrayType((LLVMTypeRef)element_type, (unsigned)count) : 0;
}

void *kn_sh_llvm_type_of(void *value)
{
    return value ? LLVMTypeOf((LLVMValueRef)value) : 0;
}

static int run_module_passes(KnShLlvmModule *state, const char *pipeline)
{
    LLVMPassBuilderOptionsRef options = LLVMCreatePassBuilderOptions();
    LLVMErrorRef error = LLVMRunPasses(state->module, pipeline,
        state->target_machine, options);
    LLVMDisposePassBuilderOptions(options);
    if (error)
    {
        char *message = LLVMGetErrorMessage(error);
        set_error(message);
        LLVMDisposeErrorMessage(message);
        return 0;
    }
    return 1;
}

void kn_sh_llvm_ir_options(void *module_handle, const char *cpu, int fast_math)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (state) kn_apply_ir_options(state->module, cpu, fast_math);
}

int kn_sh_llvm_prepare_unoptimized_lto(void *module_handle)
{
    // LLD resolves externals before code generation even for dead target branches.
    KnShLlvmModule *state = module_state(module_handle);
    return state && run_module_passes(state, "function(simplifycfg),globaldce,strip-dead-prototypes");
}

int kn_sh_llvm_prune_unused(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && run_module_passes(state, "globaldce");
}

int kn_sh_llvm_write_bitcode(void *module_handle, const char *pipeline,
                             const char *path)
{
    KnShLlvmModule *state = module_state(module_handle);
    clear_error();
    if (!state || !path || !*path || !pipeline || !*pipeline) {
        set_error("invalid LLVM module, pass pipeline or bitcode path");
        return 0;
    }
    if (!run_module_passes(state, pipeline)) return 0;
    if (LLVMWriteBitcodeToFile(state->module, path) != 0) {
        set_error("could not write LLVM bitcode");
        return 0;
    }
    return 1;
}

int kn_sh_llvm_set_dll_export(void *global)
{
    if (!global) return 0;
    LLVMSetDLLStorageClass((LLVMValueRef)global, LLVMDLLExportStorageClass);
    return 1;
}

int kn_sh_llvm_link_ir(void *module_handle, const char *ir)
{
    KnShLlvmModule *state = module_state(module_handle);
    LLVMModuleRef source = 0;
    char *message = 0;
    if (!state || !ir) return 0;
    clear_error();
    LLVMMemoryBufferRef buffer = LLVMCreateMemoryBufferWithMemoryRangeCopy(
        ir, strlen(ir), "kinal.selfhost.helpers");
    if (LLVMParseIRInContext(state->context, buffer, &source, &message))
    {
        set_error(message);
        LLVMDisposeMessage(message);
        return 0;
    }
    LLVMSetTarget(source, LLVMGetTarget(state->module));
    LLVMSetDataLayout(source, LLVMGetDataLayoutStr(state->module));
    if (LLVMVerifyModule(source, LLVMReturnStatusAction, &message))
    {
        set_error(message);
        LLVMDisposeMessage(message);
        LLVMDisposeModule(source);
        return 0;
    }
    LLVMDisposeMessage(message);
    if (LLVMLinkModules2(state->module, source))
    {
        set_error("LLVM IR import failed");
        return 0;
    }
    return 1;
}

void *kn_sh_llvm_add_function(void *module_handle, const char *name, void *function_type)
{
    KnShLlvmModule *state = module_state(module_handle);
    LLVMValueRef existing;
    if (!state || !function_type || !name || !name[0])
        return 0;
    existing = LLVMGetNamedFunction(state->module, name);
    return existing ? existing : LLVMAddFunction(state->module, name, (LLVMTypeRef)function_type);
}

void *kn_sh_llvm_get_function(void *module_handle, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && name ? LLVMGetNamedFunction(state->module, name) : 0;
}

void *kn_sh_llvm_get_parameter(void *function, int index)
{
    if (!function || index < 0 || (unsigned)index >= LLVMCountParams((LLVMValueRef)function))
        return 0;
    return LLVMGetParam((LLVMValueRef)function, (unsigned)index);
}

void *kn_sh_llvm_append_block(void *module_handle, void *function, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && function ? LLVMAppendBasicBlockInContext(
        state->context, (LLVMValueRef)function, safe_name(name)) : 0;
}

void kn_sh_llvm_position_at_end(void *module_handle, void *block)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (state && block)
        LLVMPositionBuilderAtEnd(state->builder, (LLVMBasicBlockRef)block);
}

void *kn_sh_llvm_current_block(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state ? LLVMGetInsertBlock(state->builder) : 0;
}

void *kn_sh_llvm_current_function(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    LLVMBasicBlockRef block = state ? LLVMGetInsertBlock(state->builder) : 0;
    return block ? LLVMGetBasicBlockParent(block) : 0;
}

int kn_sh_llvm_block_is_terminated(void *block)
{
    return block && LLVMGetBasicBlockTerminator((LLVMBasicBlockRef)block) ? 1 : 0;
}

void *kn_sh_llvm_const_int(void *integer_type, int64_t value, int sign_extend)
{
    if (!integer_type || LLVMGetTypeKind((LLVMTypeRef)integer_type) != LLVMIntegerTypeKind)
        return 0;
    return LLVMConstInt((LLVMTypeRef)integer_type, (unsigned long long)(uint64_t)value, sign_extend);
}

void *kn_sh_llvm_const_struct(void *type, void *values, int count)
{
    if (!type || count < 0 || (count && !values) ||
        LLVMGetTypeKind((LLVMTypeRef)type) != LLVMStructTypeKind) return 0;
    if (LLVMIsOpaqueStruct((LLVMTypeRef)type) || LLVMCountStructElementTypes((LLVMTypeRef)type) != (unsigned)count)
        return 0;
    for (int i = 0; i < count; ++i)
    {
        LLVMValueRef value = ((LLVMValueRef *)values)[i];
        if (!value || !LLVMIsConstant(value) ||
            LLVMTypeOf(value) != LLVMStructGetTypeAtIndex((LLVMTypeRef)type, (unsigned)i)) return 0;
    }
    return LLVMConstNamedStruct((LLVMTypeRef)type, (LLVMValueRef *)values, (unsigned)count);
}

void *kn_sh_llvm_const_array(void *element_type, void *values, int count)
{
    if (!element_type || count < 0 || (count && !values)) return 0;
    for (int i = 0; i < count; ++i)
    {
        LLVMValueRef value = ((LLVMValueRef *)values)[i];
        if (!value || !LLVMIsConstant(value) || LLVMTypeOf(value) != (LLVMTypeRef)element_type) return 0;
    }
    return LLVMConstArray2((LLVMTypeRef)element_type, (LLVMValueRef *)values, (uint64_t)count);
}

void *kn_sh_llvm_const_gep(void *element_type, void *pointer, void *indices, int count)
{
    if (!element_type || !pointer || count < 0 || (count && !indices)) return 0;
    if (!LLVMIsConstant((LLVMValueRef)pointer) ||
        LLVMGetTypeKind(LLVMTypeOf((LLVMValueRef)pointer)) != LLVMPointerTypeKind) return 0;
    for (int i = 0; i < count; ++i)
    {
        LLVMValueRef index = ((LLVMValueRef *)indices)[i];
        if (!index || !LLVMIsConstant(index) || LLVMGetTypeKind(LLVMTypeOf(index)) != LLVMIntegerTypeKind)
            return 0;
    }
    return LLVMConstInBoundsGEP2((LLVMTypeRef)element_type, (LLVMValueRef)pointer,
        (LLVMValueRef *)indices, (unsigned)count);
}

void *kn_sh_llvm_const_int_to_ptr(void *value, void *type)
{
    if (!value || !type || !LLVMIsConstant((LLVMValueRef)value) ||
        LLVMGetTypeKind((LLVMTypeRef)type) != LLVMPointerTypeKind ||
        LLVMGetTypeKind(LLVMTypeOf((LLVMValueRef)value)) != LLVMIntegerTypeKind) return 0;
    return LLVMConstIntToPtr((LLVMValueRef)value, (LLVMTypeRef)type);
}

void *kn_sh_llvm_const_float(void *float_type, double value)
{
    return float_type ? LLVMConstReal((LLVMTypeRef)float_type, value) : 0;
}

void *kn_sh_llvm_const_null(void *type)
{
    return type ? LLVMConstNull((LLVMTypeRef)type) : 0;
}

void *kn_sh_llvm_const_undef(void *type)
{
    return type ? LLVMGetUndef((LLVMTypeRef)type) : 0;
}

void *kn_sh_llvm_add_global(void *module_handle, void *type, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && type ? LLVMAddGlobal(state->module, (LLVMTypeRef)type,
        safe_name(name)) : 0;
}

int kn_sh_llvm_set_private_linkage(void *global)
{
    if (!global || !LLVMIsAGlobalValue((LLVMValueRef)global)) return 0;
    LLVMSetLinkage((LLVMValueRef)global, LLVMPrivateLinkage);
    return 1;
}

int kn_sh_llvm_set_initializer(void *global, void *value)
{
    if (!global || !value) return 0;
    LLVMSetInitializer((LLVMValueRef)global, (LLVMValueRef)value);
    return 1;
}

int kn_sh_llvm_set_call_convention(void *function, int convention)
{
    if (!function || !LLVMIsAFunction((LLVMValueRef)function) || convention < 0)
        return 0;
    LLVMSetFunctionCallConv((LLVMValueRef)function, (unsigned)convention);
    return 1;
}

int kn_sh_llvm_set_alignment(void *value, int alignment)
{
    if (!value || alignment <= 0) return 0;
    LLVMSetAlignment((LLVMValueRef)value, (unsigned)alignment);
    return 1;
}

int kn_sh_llvm_add_function_enum_attribute(void *function, const char *name, uint64_t value)
{
    LLVMValueRef fn = (LLVMValueRef)function;
    if (!fn || !LLVMIsAFunction(fn) || !name) return 0;
    unsigned kind = LLVMGetEnumAttributeKindForName(name, strlen(name));
    if (!kind) return 0;
    LLVMContextRef context = LLVMGetTypeContext(LLVMTypeOf(fn));
    LLVMAddAttributeAtIndex(fn, LLVMAttributeFunctionIndex,
                            LLVMCreateEnumAttribute(context, kind, value));
    return 1;
}

void *kn_sh_llvm_build_global_string(void *module_handle, const char *text, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    LLVMValueRef value;
    LLVMTypeRef storage_type;
    LLVMValueRef storage;
    LLVMValueRef indices[2];
    uint64_t length = 0;
    if (!state) return 0;
    if (!text) text = "";
    while (text[length]) length++;
    value = LLVMConstStringInContext(state->context, text, (unsigned)length, 0);
    storage_type = LLVMArrayType(LLVMInt8TypeInContext(state->context),
                                 (unsigned)(length + 1));
    storage = LLVMAddGlobal(state->module, storage_type, safe_name(name));
    LLVMSetLinkage(storage, LLVMPrivateLinkage);
    LLVMSetGlobalConstant(storage, 1);
    LLVMSetInitializer(storage, value);
    indices[0] = LLVMConstInt(LLVMInt32TypeInContext(state->context), 0, 0);
    indices[1] = LLVMConstInt(LLVMInt32TypeInContext(state->context), 0, 0);
    return LLVMConstInBoundsGEP2(storage_type, storage, indices, 2);
}

int kn_sh_llvm_set_volatile(void *instruction, int enabled)
{
    LLVMValueRef value = (LLVMValueRef)instruction;
    if (!value || (!LLVMIsALoadInst(value) && !LLVMIsAStoreInst(value))) return 0;
    LLVMSetVolatile(value, enabled != 0);
    return 1;
}

int kn_sh_llvm_set_section(void *global, const char *section)
{
    if (!global || !LLVMIsAGlobalObject((LLVMValueRef)global) || !section) return 0;
    LLVMSetSection((LLVMValueRef)global, section);
    return 1;
}

void *kn_sh_llvm_build_unreachable(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state ? LLVMBuildUnreachable(state->builder) : 0;
}

#define KN_SH_BUILD_BINARY(name, llvm_name) \
void *name(void *module_handle, void *left, void *right, const char *value_name) \
{ \
    KnShLlvmModule *state = module_state(module_handle); \
    return state && left && right ? llvm_name(state->builder, (LLVMValueRef)left, \
        (LLVMValueRef)right, safe_name(value_name)) : 0; \
}

void *kn_sh_llvm_build_alloca(void *module_handle, void *type, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    LLVMBasicBlockRef current;
    LLVMValueRef function;
    LLVMBasicBlockRef entry;
    LLVMValueRef first;
    LLVMValueRef value;
    if (!state || !type) return 0;
    current = LLVMGetInsertBlock(state->builder);
    if (!current) return 0;
    function = LLVMGetBasicBlockParent(current);
    entry = function ? LLVMGetEntryBasicBlock(function) : 0;
    if (!entry) return 0;
    first = LLVMGetFirstInstruction(entry);
    if (first) LLVMPositionBuilderBefore(state->builder, first);
    else LLVMPositionBuilderAtEnd(state->builder, entry);
    value = LLVMBuildAlloca(state->builder, (LLVMTypeRef)type, safe_name(name));
    LLVMPositionBuilderAtEnd(state->builder, current);
    return value;
}

void *kn_sh_llvm_build_load(void *module_handle, void *type, void *pointer, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && type && pointer ? LLVMBuildLoad2(state->builder, (LLVMTypeRef)type,
        (LLVMValueRef)pointer, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_store(void *module_handle, void *value, void *pointer)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && value && pointer ? LLVMBuildStore(state->builder,
        (LLVMValueRef)value, (LLVMValueRef)pointer) : 0;
}

void *kn_sh_llvm_build_struct_gep(void *module_handle, void *struct_type,
                                  void *pointer, int index, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && struct_type && pointer && index >= 0 ? LLVMBuildStructGEP2(
        state->builder, (LLVMTypeRef)struct_type, (LLVMValueRef)pointer,
        (unsigned)index, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_gep(void *module_handle, void *element_type, void *pointer,
                           void *indices, int index_count, int in_bounds,
                           const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (!state || !element_type || !pointer || index_count < 0 ||
        (index_count > 0 && !indices))
        return 0;
    if (in_bounds)
        return LLVMBuildInBoundsGEP2(state->builder, (LLVMTypeRef)element_type,
            (LLVMValueRef)pointer, (LLVMValueRef *)indices,
            (unsigned)index_count, safe_name(name));
    return LLVMBuildGEP2(state->builder, (LLVMTypeRef)element_type,
        (LLVMValueRef)pointer, (LLVMValueRef *)indices,
        (unsigned)index_count, safe_name(name));
}

void *kn_sh_llvm_build_extract_value(void *module_handle, void *aggregate,
                                     int index, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && aggregate && index >= 0 ? LLVMBuildExtractValue(state->builder,
        (LLVMValueRef)aggregate, (unsigned)index, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_insert_value(void *module_handle, void *aggregate,
                                    void *value, int index, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && aggregate && value && index >= 0 ? LLVMBuildInsertValue(
        state->builder, (LLVMValueRef)aggregate, (LLVMValueRef)value,
        (unsigned)index, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_size_of(void *type)
{
    return type ? LLVMSizeOf((LLVMTypeRef)type) : 0;
}

int kn_sh_llvm_abi_alignment(void *module_handle, void *type)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (!state || !state->target_machine || !type ||
        !LLVMTypeIsSized((LLVMTypeRef)type))
    {
        set_error("ABI alignment requires a sized type and configured target");
        return 0;
    }
    return (int)LLVMABIAlignmentOfType(LLVMGetModuleDataLayout(state->module),
                                      (LLVMTypeRef)type);
}

KN_SH_BUILD_BINARY(kn_sh_llvm_build_add, LLVMBuildAdd)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_sub, LLVMBuildSub)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_mul, LLVMBuildMul)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_sdiv, LLVMBuildSDiv)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_srem, LLVMBuildSRem)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_udiv, LLVMBuildUDiv)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_urem, LLVMBuildURem)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_fadd, LLVMBuildFAdd)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_fsub, LLVMBuildFSub)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_fmul, LLVMBuildFMul)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_fdiv, LLVMBuildFDiv)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_frem, LLVMBuildFRem)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_and, LLVMBuildAnd)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_or, LLVMBuildOr)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_xor, LLVMBuildXor)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_shl, LLVMBuildShl)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_ashr, LLVMBuildAShr)
KN_SH_BUILD_BINARY(kn_sh_llvm_build_lshr, LLVMBuildLShr)

void *kn_sh_llvm_build_neg(void *module_handle, void *value, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && value ? LLVMBuildNeg(state->builder, (LLVMValueRef)value, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_fneg(void *module_handle, void *value, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && value ? LLVMBuildFNeg(state->builder, (LLVMValueRef)value, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_not(void *module_handle, void *value, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && value ? LLVMBuildNot(state->builder, (LLVMValueRef)value, safe_name(name)) : 0;
}

void *kn_sh_llvm_build_icmp(void *module_handle, int predicate, void *left,
                            void *right, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && left && right ? LLVMBuildICmp(state->builder,
        (LLVMIntPredicate)predicate, (LLVMValueRef)left, (LLVMValueRef)right,
        safe_name(name)) : 0;
}

void *kn_sh_llvm_build_fcmp(void *module_handle, int predicate, void *left,
                            void *right, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && left && right ? LLVMBuildFCmp(state->builder,
        (LLVMRealPredicate)predicate, (LLVMValueRef)left, (LLVMValueRef)right,
        safe_name(name)) : 0;
}

void *kn_sh_llvm_build_select(void *module_handle, void *condition,
                              void *when_true, void *when_false, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && condition && when_true && when_false ? LLVMBuildSelect(
        state->builder, (LLVMValueRef)condition, (LLVMValueRef)when_true,
        (LLVMValueRef)when_false, safe_name(name)) : 0;
}

#define KN_SH_BUILD_CAST(name, llvm_name) \
void *name(void *module_handle, void *value, void *type, const char *value_name) \
{ \
    KnShLlvmModule *state = module_state(module_handle); \
    return state && value && type ? llvm_name(state->builder, (LLVMValueRef)value, \
        (LLVMTypeRef)type, safe_name(value_name)) : 0; \
}

KN_SH_BUILD_CAST(kn_sh_llvm_build_bitcast, LLVMBuildBitCast)
KN_SH_BUILD_CAST(kn_sh_llvm_build_zext, LLVMBuildZExt)
KN_SH_BUILD_CAST(kn_sh_llvm_build_sext, LLVMBuildSExt)
KN_SH_BUILD_CAST(kn_sh_llvm_build_trunc, LLVMBuildTrunc)
KN_SH_BUILD_CAST(kn_sh_llvm_build_fp_ext, LLVMBuildFPExt)
KN_SH_BUILD_CAST(kn_sh_llvm_build_fp_trunc, LLVMBuildFPTrunc)
KN_SH_BUILD_CAST(kn_sh_llvm_build_ptr_to_int, LLVMBuildPtrToInt)
KN_SH_BUILD_CAST(kn_sh_llvm_build_int_to_ptr, LLVMBuildIntToPtr)
KN_SH_BUILD_CAST(kn_sh_llvm_build_si_to_fp, LLVMBuildSIToFP)
KN_SH_BUILD_CAST(kn_sh_llvm_build_ui_to_fp, LLVMBuildUIToFP)
KN_SH_BUILD_CAST(kn_sh_llvm_build_fp_to_si, LLVMBuildFPToSI)
KN_SH_BUILD_CAST(kn_sh_llvm_build_fp_to_ui, LLVMBuildFPToUI)

void *kn_sh_llvm_build_call(void *module_handle, void *function_type,
                            void *function, void *arguments,
                            int argument_count, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    if (!state || !function_type || !function || argument_count < 0 ||
        (argument_count > 0 && !arguments))
        return 0;
    LLVMValueRef call = LLVMBuildCall2(state->builder, (LLVMTypeRef)function_type,
                          (LLVMValueRef)function, (LLVMValueRef *)arguments,
                          (unsigned)argument_count, safe_name(name));
    if (LLVMIsAFunction((LLVMValueRef)function))
        LLVMSetInstructionCallConv(call, LLVMGetFunctionCallConv((LLVMValueRef)function));
    return call;
}

void *kn_sh_llvm_build_return(void *module_handle, void *value)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && value ? LLVMBuildRet(state->builder, (LLVMValueRef)value) : 0;
}

void *kn_sh_llvm_build_return_void(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state ? LLVMBuildRetVoid(state->builder) : 0;
}

void *kn_sh_llvm_build_branch(void *module_handle, void *destination)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && destination ? LLVMBuildBr(state->builder,
        (LLVMBasicBlockRef)destination) : 0;
}

void *kn_sh_llvm_build_cond_branch(void *module_handle, void *condition,
                                   void *when_true, void *when_false)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && condition && when_true && when_false ? LLVMBuildCondBr(
        state->builder, (LLVMValueRef)condition, (LLVMBasicBlockRef)when_true,
        (LLVMBasicBlockRef)when_false) : 0;
}

void *kn_sh_llvm_build_phi(void *module_handle, void *type, const char *name)
{
    KnShLlvmModule *state = module_state(module_handle);
    return state && type ? LLVMBuildPhi(state->builder, (LLVMTypeRef)type,
        safe_name(name)) : 0;
}

int kn_sh_llvm_phi_add_incoming(void *phi, void *value, void *block)
{
    LLVMValueRef incoming_value;
    LLVMBasicBlockRef incoming_block;
    if (!phi || !value || !block)
        return 0;
    incoming_value = (LLVMValueRef)value;
    incoming_block = (LLVMBasicBlockRef)block;
    LLVMAddIncoming((LLVMValueRef)phi, &incoming_value, &incoming_block, 1);
    return 1;
}

int kn_sh_llvm_verify_module(void *module_handle)
{
    KnShLlvmModule *state = module_state(module_handle);
    char *message = 0;
    clear_error();
    if (!state)
    {
        set_error("invalid LLVM module handle");
        return 0;
    }
    if (LLVMVerifyModule(state->module, LLVMReturnStatusAction, &message) != 0)
    {
        set_error(message ? message : "LLVM module verification failed");
        if (message) LLVMDisposeMessage(message);
        return 0;
    }
    if (message) LLVMDisposeMessage(message);
    return 1;
}
