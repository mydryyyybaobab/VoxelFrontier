VF_LOCAL_PATH := $(call my-dir)
LOCAL_PATH := $(VF_LOCAL_PATH)
include $(LOCAL_PATH)/SDL/Android.mk
LOCAL_PATH := $(VF_LOCAL_PATH)
include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_SRC_FILES := client.c solo.c net.c core/vf-core.cpp core/vf-entry.cpp android-entry.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH) $(LOCAL_PATH)/SDL/include
LOCAL_CFLAGS := -O3 -Wall -Wextra -Werror -ffp-contract=off -fstack-protector-strong -DVF_CORE_ENTRY
LOCAL_CONLYFLAGS := -std=c11
LOCAL_CPPFLAGS := -std=c++20
LOCAL_CPP_FEATURES := exceptions
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_LDLIBS := -lm
include $(BUILD_SHARED_LIBRARY)
