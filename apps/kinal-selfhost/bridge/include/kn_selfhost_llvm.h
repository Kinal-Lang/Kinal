#ifndef KN_SELFHOST_LLVM_H
#define KN_SELFHOST_LLVM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Stable, ownership-explicit ABI used by the Kinal compiler. LLVM objects
 * never cross this boundary directly; every handle is owned by the bridge.
 */
int kn_sh_llvm_version_major(void);
void *kn_sh_llvm_module_create(const char *name);
void kn_sh_llvm_discard_value_names(void *module_handle);
/* Select the machine and data layout before IR lowering; owned by the module. */
int kn_sh_llvm_module_set_target(void *module_handle, const char *target_triple);
void kn_sh_llvm_module_dispose(void *module_handle);
int kn_sh_llvm_build_probe(void *module_handle, const char *function_name,
                           int return_value);
/* The returned IR text is malloc-owned and must be released by the caller. */
char *kn_sh_llvm_module_ir(void *module_handle);
int kn_sh_llvm_write_ir(void *module_handle, const char *path);
int kn_sh_llvm_write_bitcode(void *module_handle, const char *pipeline,
                             const char *path);
void kn_sh_llvm_erase_isolated_calls(void *function, void **calls, int count);
int kn_sh_llvm_has_uses(void *value);
int kn_sh_llvm_emit_object(void *module_handle, const char *target_triple,
                           const char *output_path);
int kn_sh_llvm_emit_assembly(void *module_handle, const char *target_triple,
                             const char *output_path);
const char *kn_sh_llvm_last_error(void);

/* Types. */
void *kn_sh_llvm_type_void(void *module_handle);
void *kn_sh_llvm_type_int(void *module_handle, int bits);
void *kn_sh_llvm_type_float(void *module_handle, int bits);
void *kn_sh_llvm_type_pointer(void *element_type);
void *kn_sh_llvm_type_named_struct(void *module_handle, const char *name);
void *kn_sh_llvm_type_literal_struct(void *module_handle, void *fields,
                                    int field_count, int packed);
int kn_sh_llvm_type_set_struct_body(void *struct_type, void *fields,
                                    int field_count, int packed);
void *kn_sh_llvm_type_function(void *return_type, void *parameters,
                               int parameter_count, int variadic);
void *kn_sh_llvm_type_array(void *element_type, int count);
void *kn_sh_llvm_type_of(void *value);

/* Functions, blocks, and constants. */
int kn_sh_llvm_prune_unused(void *module_handle);
int kn_sh_llvm_set_dll_export(void *global);
int kn_sh_llvm_link_ir(void *module_handle, const char *ir);
void *kn_sh_llvm_add_function(void *module_handle, const char *name,
                              void *function_type);
void *kn_sh_llvm_get_function(void *module_handle, const char *name);
void *kn_sh_llvm_get_parameter(void *function, int index);
void *kn_sh_llvm_append_block(void *module_handle, void *function,
                              const char *name);
void kn_sh_llvm_position_at_end(void *module_handle, void *block);
void *kn_sh_llvm_current_block(void *module_handle);
void *kn_sh_llvm_current_function(void *module_handle);
int kn_sh_llvm_block_is_terminated(void *block);
void *kn_sh_llvm_const_int(void *integer_type, int64_t value,
                           int sign_extend);
void *kn_sh_llvm_const_float(void *float_type, double value);
void *kn_sh_llvm_const_null(void *type);
void *kn_sh_llvm_const_undef(void *type);
void *kn_sh_llvm_const_struct(void *type, void *values, int count);
void *kn_sh_llvm_const_array(void *element_type, void *values, int count);
void *kn_sh_llvm_const_gep(void *element_type, void *pointer, void *indices, int count);
void *kn_sh_llvm_const_int_to_ptr(void *value, void *type);
void *kn_sh_llvm_add_global(void *module_handle, void *type, const char *name);
int kn_sh_llvm_set_initializer(void *global, void *value);
int kn_sh_llvm_set_private_linkage(void *global);
int kn_sh_llvm_set_call_convention(void *function, int convention);
int kn_sh_llvm_add_function_enum_attribute(void *function, const char *name, uint64_t value);
int kn_sh_llvm_set_alignment(void *value, int alignment);
int kn_sh_llvm_set_volatile(void *instruction, int enabled);
int kn_sh_llvm_set_section(void *global, const char *section);
void *kn_sh_llvm_build_unreachable(void *module_handle);
void *kn_sh_llvm_build_global_string(void *module_handle, const char *text,
                                     const char *name);

/* Memory and aggregate instructions. Alloca is placed in the function entry. */
void *kn_sh_llvm_build_alloca(void *module_handle, void *type,
                              const char *name);
void *kn_sh_llvm_build_load(void *module_handle, void *type, void *pointer,
                            const char *name);
void *kn_sh_llvm_build_store(void *module_handle, void *value, void *pointer);
void *kn_sh_llvm_build_struct_gep(void *module_handle, void *struct_type,
                                  void *pointer, int index, const char *name);
void *kn_sh_llvm_build_gep(void *module_handle, void *element_type,
                           void *pointer, void *indices, int index_count,
                           int in_bounds, const char *name);
void *kn_sh_llvm_build_extract_value(void *module_handle, void *aggregate,
                                     int index, const char *name);
void *kn_sh_llvm_build_insert_value(void *module_handle, void *aggregate,
                                    void *value, int index, const char *name);
void *kn_sh_llvm_build_size_of(void *type);
int kn_sh_llvm_abi_alignment(void *module_handle, void *type);

/* Scalar instructions and casts. */
void *kn_sh_llvm_build_add(void *module_handle, void *left, void *right,
                           const char *name);
void *kn_sh_llvm_build_sub(void *module_handle, void *left, void *right,
                           const char *name);
void *kn_sh_llvm_build_mul(void *module_handle, void *left, void *right,
                           const char *name);
void *kn_sh_llvm_build_sdiv(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_srem(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_udiv(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_urem(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_fadd(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_fsub(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_fmul(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_fdiv(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_frem(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_fneg(void *module_handle, void *value,
                            const char *name);
void *kn_sh_llvm_build_and(void *module_handle, void *left, void *right,
                           const char *name);
void *kn_sh_llvm_build_or(void *module_handle, void *left, void *right,
                          const char *name);
void *kn_sh_llvm_build_xor(void *module_handle, void *left, void *right,
                           const char *name);
void *kn_sh_llvm_build_shl(void *module_handle, void *left, void *right,
                           const char *name);
void *kn_sh_llvm_build_ashr(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_lshr(void *module_handle, void *left, void *right,
                            const char *name);
void *kn_sh_llvm_build_neg(void *module_handle, void *value,
                           const char *name);
void *kn_sh_llvm_build_not(void *module_handle, void *value,
                           const char *name);
void *kn_sh_llvm_build_icmp(void *module_handle, int predicate, void *left,
                            void *right, const char *name);
void *kn_sh_llvm_build_fcmp(void *module_handle, int predicate, void *left,
                            void *right, const char *name);
void *kn_sh_llvm_build_select(void *module_handle, void *condition,
                              void *when_true, void *when_false,
                              const char *name);
void *kn_sh_llvm_build_bitcast(void *module_handle, void *value, void *type,
                               const char *name);
void *kn_sh_llvm_build_zext(void *module_handle, void *value, void *type,
                            const char *name);
void *kn_sh_llvm_build_sext(void *module_handle, void *value, void *type,
                            const char *name);
void *kn_sh_llvm_build_trunc(void *module_handle, void *value, void *type,
                             const char *name);
void *kn_sh_llvm_build_fp_ext(void *module_handle, void *value, void *type,
                              const char *name);
void *kn_sh_llvm_build_fp_trunc(void *module_handle, void *value, void *type,
                                const char *name);
void *kn_sh_llvm_build_ptr_to_int(void *module_handle, void *value, void *type,
                                  const char *name);
void *kn_sh_llvm_build_int_to_ptr(void *module_handle, void *value, void *type,
                                  const char *name);
void *kn_sh_llvm_build_si_to_fp(void *module_handle, void *value, void *type,
                               const char *name);
void *kn_sh_llvm_build_ui_to_fp(void *module_handle, void *value, void *type,
                               const char *name);
void *kn_sh_llvm_build_fp_to_si(void *module_handle, void *value, void *type,
                               const char *name);
void *kn_sh_llvm_build_fp_to_ui(void *module_handle, void *value, void *type,
                               const char *name);

/* Calls and control flow. */
void *kn_sh_llvm_build_call(void *module_handle, void *function_type,
                            void *function, void *arguments,
                            int argument_count, const char *name);
void *kn_sh_llvm_build_return(void *module_handle, void *value);
void *kn_sh_llvm_build_return_void(void *module_handle);
void *kn_sh_llvm_build_branch(void *module_handle, void *destination);
void *kn_sh_llvm_build_cond_branch(void *module_handle, void *condition,
                                   void *when_true, void *when_false);
void *kn_sh_llvm_build_phi(void *module_handle, void *type,
                           const char *name);
int kn_sh_llvm_phi_add_incoming(void *phi, void *value, void *block);
void kn_sh_llvm_ir_options(void *module_handle, const char *cpu, int fast_math);
int kn_sh_llvm_prepare_unoptimized_lto(void *module_handle);
int kn_sh_llvm_verify_module(void *module_handle);

#ifdef __cplusplus
}
#endif

#endif
