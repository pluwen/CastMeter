# 用法：cmake -DPLIST=<Info.plist 路径> -DUSAGE=<权限说明文本> -P InjectMicUsagePlist.cmake
# 幂等注入 NSMicrophoneUsageDescription。
# 不经 shell（execute_process 直接传 argv），中文文本安全。

if (NOT EXISTS "${PLIST}")
    message (WARNING "InjectMicUsagePlist: plist 不存在: ${PLIST}")
    return()
endif()

execute_process (COMMAND /usr/libexec/PlistBuddy -c "Print :NSMicrophoneUsageDescription" "${PLIST}"
                 OUTPUT_QUIET ERROR_QUIET
                 RESULT_VARIABLE result)

if (result EQUAL 0)
    execute_process (COMMAND /usr/libexec/PlistBuddy -c "Set :NSMicrophoneUsageDescription ${USAGE}" "${PLIST}"
                     COMMAND_ERROR_IS_FATAL ANY)
else()
    execute_process (COMMAND /usr/libexec/PlistBuddy -c "Add :NSMicrophoneUsageDescription string ${USAGE}" "${PLIST}"
                     COMMAND_ERROR_IS_FATAL ANY)
endif()

message (STATUS "NSMicrophoneUsageDescription 已写入 ${PLIST}")
