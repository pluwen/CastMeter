# 用法：cmake -DPLIST=<Info.plist> -DKEY=<键名> -DVALUE=<值> -P SetPlistKey.cmake
# 幂等写入 plist 字符串键（存在则 Set，不存在则 Add）。不经 shell，值可含空格/中文。

if (NOT EXISTS "${PLIST}")
    message (WARNING "SetPlistKey: plist 不存在: ${PLIST}")
    return()
endif()

execute_process (COMMAND /usr/libexec/PlistBuddy -c "Print :${KEY}" "${PLIST}"
                 OUTPUT_QUIET ERROR_QUIET
                 RESULT_VARIABLE result)

if (result EQUAL 0)
    execute_process (COMMAND /usr/libexec/PlistBuddy -c "Set :${KEY} ${VALUE}" "${PLIST}"
                     COMMAND_ERROR_IS_FATAL ANY)
else()
    execute_process (COMMAND /usr/libexec/PlistBuddy -c "Add :${KEY} string ${VALUE}" "${PLIST}"
                     COMMAND_ERROR_IS_FATAL ANY)
endif()

message (STATUS "${KEY} 已写入 ${PLIST}")
