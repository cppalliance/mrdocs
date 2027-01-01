//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

// The preprocessor helpers behind the MRDOCS_DESCRIBE_* macros.

#ifndef MRDOCS_API_SUPPORT_DESCRIBE_DETAIL_PREPROCESSOR_HPP
#define MRDOCS_API_SUPPORT_DESCRIBE_DETAIL_PREPROCESSOR_HPP

// --- Utilities -----------------------------------------------------

#define MRDOCS_PP_EXPAND(x) x

#define MRDOCS_PP_CAT(x, y) MRDOCS_PP_CAT_I(x, y)
#define MRDOCS_PP_CAT_I(x, ...) x ## __VA_ARGS__

// --- Empty-argument detection --------------------------------------

#define MRDOCS_PP_IS_PAREN_I(x)                                     \
    MRDOCS_PP_CAT(                                                  \
        MRDOCS_PP_IS_PAREN_I_, MRDOCS_PP_IS_PAREN_II x)
#define MRDOCS_PP_IS_PAREN_II(...) 0
#define MRDOCS_PP_IS_PAREN_I_0 1,
#define MRDOCS_PP_IS_PAREN_I_MRDOCS_PP_IS_PAREN_II 0,

#define MRDOCS_PP_FIRST(x)    MRDOCS_PP_FIRST_I(x)
#define MRDOCS_PP_FIRST_I(x, ...) x

#define MRDOCS_PP_IS_PAREN(x) \
    MRDOCS_PP_FIRST(MRDOCS_PP_IS_PAREN_I(x))

#define MRDOCS_PP_EMPTY

#define MRDOCS_PP_IS_EMPTY(x) \
    MRDOCS_PP_IS_EMPTY_I(                                           \
        MRDOCS_PP_IS_PAREN(x),                                      \
        MRDOCS_PP_IS_PAREN(x MRDOCS_PP_EMPTY ()))
#define MRDOCS_PP_IS_EMPTY_I(x, y)     MRDOCS_PP_IS_EMPTY_II(x, y)
#define MRDOCS_PP_IS_EMPTY_II(x, y)    MRDOCS_PP_IS_EMPTY_III(x, y)
#define MRDOCS_PP_IS_EMPTY_III(x, y)   MRDOCS_PP_IS_EMPTY_III_ ## x ## y
#define MRDOCS_PP_IS_EMPTY_III_00 0
#define MRDOCS_PP_IS_EMPTY_III_01 1
#define MRDOCS_PP_IS_EMPTY_III_10 0
#define MRDOCS_PP_IS_EMPTY_III_11 0

#define MRDOCS_PP_CALL(F, a, x) \
    MRDOCS_PP_CAT(MRDOCS_PP_CALL_I_, MRDOCS_PP_IS_EMPTY(x))(F, a, x)
#define MRDOCS_PP_CALL_I_0(F, a, x)  F(a, x)
#define MRDOCS_PP_CALL_I_1(F, a, x)

// --- For-each ------------------------------------------------------

#define MRDOCS_PP_FOR_EACH_0(F, a)
#define MRDOCS_PP_FOR_EACH_1(F, a, x)      MRDOCS_PP_CALL(F, a, x)
#define MRDOCS_PP_FOR_EACH_2(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_1(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_3(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_2(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_4(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_3(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_5(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_4(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_6(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_5(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_7(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_6(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_8(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_7(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_9(F, a, x, ...)  MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_8(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_10(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_9(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_11(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_10(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_12(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_11(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_13(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_12(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_14(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_13(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_15(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_14(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_16(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_15(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_17(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_16(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_18(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_17(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_19(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_18(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_20(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_19(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_21(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_20(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_22(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_21(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_23(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_22(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_24(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_23(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_25(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_24(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_26(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_25(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_27(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_26(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_28(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_27(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_29(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_28(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_30(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_29(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_31(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_30(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_32(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_31(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_33(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_32(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_34(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_33(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_35(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_34(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_36(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_35(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_37(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_36(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_38(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_37(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_39(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_38(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_40(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_39(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_41(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_40(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_42(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_41(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_43(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_42(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_44(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_43(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_45(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_44(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_46(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_45(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_47(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_46(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_48(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_47(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_49(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_48(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_50(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_49(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_51(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_50(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_52(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_51(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_53(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_52(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_54(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_53(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_55(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_54(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_56(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_55(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_57(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_56(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_58(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_57(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_59(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_58(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_60(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_59(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_61(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_60(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_62(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_61(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_63(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_62(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_64(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_63(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_65(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_64(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_66(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_65(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_67(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_66(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_68(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_67(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_69(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_68(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_70(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_69(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_71(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_70(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_72(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_71(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_73(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_72(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_74(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_73(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_75(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_74(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_76(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_75(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_77(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_76(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_78(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_77(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_79(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_78(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_80(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_79(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_81(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_80(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_82(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_81(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_83(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_82(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_84(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_83(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_85(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_84(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_86(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_85(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_87(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_86(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_88(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_87(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_89(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_88(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_90(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_89(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_91(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_90(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_92(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_91(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_93(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_92(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_94(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_93(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_95(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_94(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_96(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_95(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_97(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_96(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_98(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_97(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_99(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_98(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_100(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_99(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_101(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_100(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_102(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_101(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_103(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_102(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_104(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_103(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_105(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_104(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_106(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_105(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_107(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_106(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_108(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_107(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_109(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_108(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_110(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_109(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_111(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_110(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_112(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_111(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_113(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_112(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_114(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_113(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_115(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_114(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_116(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_115(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_117(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_116(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_118(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_117(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_119(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_118(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_120(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_119(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_121(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_120(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_122(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_121(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_123(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_122(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_124(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_123(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_125(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_124(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_126(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_125(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_127(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_126(F, a, __VA_ARGS__))
#define MRDOCS_PP_FOR_EACH_128(F, a, x, ...) MRDOCS_PP_EXPAND(MRDOCS_PP_CALL(F, a, x) MRDOCS_PP_FOR_EACH_127(F, a, __VA_ARGS__))

// This per-arity ladder is the standard preprocessor technique for member
// enumeration. Boost.Describe does the same: BOOST_DESCRIBE_PP_FOR_EACH is
// a fixed-maximum FOR_EACH generated the same way. It is verbose but not
// fragile, since adding arities only extends the ladder. The alternative,
// structured-binding reflection (Boost.PFR), avoids the macro but only
// works for aggregates and carries its own generated arity limit.

// --- Count arguments -----------------------------------------------

#define MRDOCS_PP_FE_EXTRACT(                                       \
    _0,  _1,  _2,  _3,  _4,  _5,  _6,  _7,  _8,  _9,                \
    _10, _11, _12, _13, _14, _15, _16, _17, _18, _19,               \
    _20, _21, _22, _23, _24, _25, _26, _27, _28, _29,               \
    _30, _31, _32, _33, _34, _35, _36, _37, _38, _39,               \
    _40, _41, _42, _43, _44, _45, _46, _47, _48, _49,               \
    _50, _51, _52, _53, _54, _55, _56, _57, _58, _59, \
    _60, _61, _62, _63, _64, _65, _66, _67, _68, _69, \
    _70, _71, _72, _73, _74, _75, _76, _77, _78, _79, \
    _80, _81, _82, _83, _84, _85, _86, _87, _88, _89, \
    _90, _91, _92, _93, _94, _95, _96, _97, _98, _99, \
    _100, _101, _102, _103, _104, _105, _106, _107, _108, _109, \
    _110, _111, _112, _113, _114, _115, _116, _117, _118, _119, \
    _120, _121, _122, _123, _124, _125, _126, _127, _128, V, ...) V

#define MRDOCS_PP_FOR_EACH(F, ...)                                  \
    MRDOCS_PP_EXPAND(MRDOCS_PP_EXPAND(                              \
        MRDOCS_PP_FE_EXTRACT(__VA_ARGS__,                           \
            MRDOCS_PP_FOR_EACH_128,                                 \
            MRDOCS_PP_FOR_EACH_127,                                 \
            MRDOCS_PP_FOR_EACH_126,                                 \
            MRDOCS_PP_FOR_EACH_125,                                 \
            MRDOCS_PP_FOR_EACH_124,                                 \
            MRDOCS_PP_FOR_EACH_123,                                 \
            MRDOCS_PP_FOR_EACH_122,                                 \
            MRDOCS_PP_FOR_EACH_121,                                 \
            MRDOCS_PP_FOR_EACH_120,                                 \
            MRDOCS_PP_FOR_EACH_119,                                 \
            MRDOCS_PP_FOR_EACH_118,                                 \
            MRDOCS_PP_FOR_EACH_117,                                 \
            MRDOCS_PP_FOR_EACH_116,                                 \
            MRDOCS_PP_FOR_EACH_115,                                 \
            MRDOCS_PP_FOR_EACH_114,                                 \
            MRDOCS_PP_FOR_EACH_113,                                 \
            MRDOCS_PP_FOR_EACH_112,                                 \
            MRDOCS_PP_FOR_EACH_111,                                 \
            MRDOCS_PP_FOR_EACH_110,                                 \
            MRDOCS_PP_FOR_EACH_109,                                 \
            MRDOCS_PP_FOR_EACH_108,                                 \
            MRDOCS_PP_FOR_EACH_107,                                 \
            MRDOCS_PP_FOR_EACH_106,                                 \
            MRDOCS_PP_FOR_EACH_105,                                 \
            MRDOCS_PP_FOR_EACH_104,                                 \
            MRDOCS_PP_FOR_EACH_103,                                 \
            MRDOCS_PP_FOR_EACH_102,                                 \
            MRDOCS_PP_FOR_EACH_101,                                 \
            MRDOCS_PP_FOR_EACH_100,                                 \
            MRDOCS_PP_FOR_EACH_99,                                 \
            MRDOCS_PP_FOR_EACH_98,                                 \
            MRDOCS_PP_FOR_EACH_97,                                 \
            MRDOCS_PP_FOR_EACH_96,                                 \
            MRDOCS_PP_FOR_EACH_95,                                 \
            MRDOCS_PP_FOR_EACH_94,                                 \
            MRDOCS_PP_FOR_EACH_93,                                 \
            MRDOCS_PP_FOR_EACH_92,                                 \
            MRDOCS_PP_FOR_EACH_91,                                 \
            MRDOCS_PP_FOR_EACH_90,                                 \
            MRDOCS_PP_FOR_EACH_89,                                 \
            MRDOCS_PP_FOR_EACH_88,                                 \
            MRDOCS_PP_FOR_EACH_87,                                 \
            MRDOCS_PP_FOR_EACH_86,                                 \
            MRDOCS_PP_FOR_EACH_85,                                 \
            MRDOCS_PP_FOR_EACH_84,                                 \
            MRDOCS_PP_FOR_EACH_83,                                 \
            MRDOCS_PP_FOR_EACH_82,                                 \
            MRDOCS_PP_FOR_EACH_81,                                 \
            MRDOCS_PP_FOR_EACH_80,                                 \
            MRDOCS_PP_FOR_EACH_79,                                 \
            MRDOCS_PP_FOR_EACH_78,                                 \
            MRDOCS_PP_FOR_EACH_77,                                 \
            MRDOCS_PP_FOR_EACH_76,                                 \
            MRDOCS_PP_FOR_EACH_75,                                 \
            MRDOCS_PP_FOR_EACH_74,                                 \
            MRDOCS_PP_FOR_EACH_73,                                 \
            MRDOCS_PP_FOR_EACH_72,                                 \
            MRDOCS_PP_FOR_EACH_71,                                 \
            MRDOCS_PP_FOR_EACH_70,                                 \
            MRDOCS_PP_FOR_EACH_69,                                 \
            MRDOCS_PP_FOR_EACH_68,                                 \
            MRDOCS_PP_FOR_EACH_67,                                 \
            MRDOCS_PP_FOR_EACH_66,                                 \
            MRDOCS_PP_FOR_EACH_65,                                 \
            MRDOCS_PP_FOR_EACH_64,                                 \
            MRDOCS_PP_FOR_EACH_63,                                 \
            MRDOCS_PP_FOR_EACH_62,                                 \
            MRDOCS_PP_FOR_EACH_61,                                 \
            MRDOCS_PP_FOR_EACH_60,                                 \
            MRDOCS_PP_FOR_EACH_59,                                 \
            MRDOCS_PP_FOR_EACH_58,                                 \
            MRDOCS_PP_FOR_EACH_57,                                 \
            MRDOCS_PP_FOR_EACH_56,                                 \
            MRDOCS_PP_FOR_EACH_55,                                 \
            MRDOCS_PP_FOR_EACH_54,                                 \
            MRDOCS_PP_FOR_EACH_53,                                 \
            MRDOCS_PP_FOR_EACH_52,                                 \
            MRDOCS_PP_FOR_EACH_51,                                 \
            MRDOCS_PP_FOR_EACH_50,                                  \
            MRDOCS_PP_FOR_EACH_49,                                  \
            MRDOCS_PP_FOR_EACH_48,                                  \
            MRDOCS_PP_FOR_EACH_47,                                  \
            MRDOCS_PP_FOR_EACH_46,                                  \
            MRDOCS_PP_FOR_EACH_45,                                  \
            MRDOCS_PP_FOR_EACH_44,                                  \
            MRDOCS_PP_FOR_EACH_43,                                  \
            MRDOCS_PP_FOR_EACH_42,                                  \
            MRDOCS_PP_FOR_EACH_41,                                  \
            MRDOCS_PP_FOR_EACH_40,                                  \
            MRDOCS_PP_FOR_EACH_39,                                  \
            MRDOCS_PP_FOR_EACH_38,                                  \
            MRDOCS_PP_FOR_EACH_37,                                  \
            MRDOCS_PP_FOR_EACH_36,                                  \
            MRDOCS_PP_FOR_EACH_35,                                  \
            MRDOCS_PP_FOR_EACH_34,                                  \
            MRDOCS_PP_FOR_EACH_33,                                  \
            MRDOCS_PP_FOR_EACH_32,                                  \
            MRDOCS_PP_FOR_EACH_31,                                  \
            MRDOCS_PP_FOR_EACH_30,                                  \
            MRDOCS_PP_FOR_EACH_29,                                  \
            MRDOCS_PP_FOR_EACH_28,                                  \
            MRDOCS_PP_FOR_EACH_27,                                  \
            MRDOCS_PP_FOR_EACH_26,                                  \
            MRDOCS_PP_FOR_EACH_25,                                  \
            MRDOCS_PP_FOR_EACH_24,                                  \
            MRDOCS_PP_FOR_EACH_23,                                  \
            MRDOCS_PP_FOR_EACH_22,                                  \
            MRDOCS_PP_FOR_EACH_21,                                  \
            MRDOCS_PP_FOR_EACH_20,                                  \
            MRDOCS_PP_FOR_EACH_19,                                  \
            MRDOCS_PP_FOR_EACH_18,                                  \
            MRDOCS_PP_FOR_EACH_17,                                  \
            MRDOCS_PP_FOR_EACH_16,                                  \
            MRDOCS_PP_FOR_EACH_15,                                  \
            MRDOCS_PP_FOR_EACH_14,                                  \
            MRDOCS_PP_FOR_EACH_13,                                  \
            MRDOCS_PP_FOR_EACH_12,                                  \
            MRDOCS_PP_FOR_EACH_11,                                  \
            MRDOCS_PP_FOR_EACH_10,                                  \
            MRDOCS_PP_FOR_EACH_9,                                   \
            MRDOCS_PP_FOR_EACH_8,                                   \
            MRDOCS_PP_FOR_EACH_7,                                   \
            MRDOCS_PP_FOR_EACH_6,                                   \
            MRDOCS_PP_FOR_EACH_5,                                   \
            MRDOCS_PP_FOR_EACH_4,                                   \
            MRDOCS_PP_FOR_EACH_3,                                   \
            MRDOCS_PP_FOR_EACH_2,                                   \
            MRDOCS_PP_FOR_EACH_1,                                   \
            MRDOCS_PP_FOR_EACH_0))(F, __VA_ARGS__))

// --- Remove the parentheses of a list ------------------------------

#define MRDOCS_PP_UNPACK(...) __VA_ARGS__

#endif // MRDOCS_API_SUPPORT_DESCRIBE_DETAIL_PREPROCESSOR_HPP
