# 以二进制方式把 3 个文件首尾拼接, 等价于 Windows 下的
#   copy /b SingleFileMaker.exe + split.txt + version.res SingleFileMaker111.exe
#
# 用 cmake -E cat 输出到 OUTPUT_FILE, 不受文本模式 / 换行转换影响。
#
# 用法: cmake -DEXE=... -DSPLIT=... -DRES=... -DOUT=... -P append_version_res.cmake

foreach(v EXE SPLIT RES OUT)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "missing -D${v}=...")
    endif()
endforeach()

execute_process(
    COMMAND ${CMAKE_COMMAND} -E cat "${EXE}" "${SPLIT}" "${RES}"
    OUTPUT_FILE "${OUT}"
    RESULT_VARIABLE rc
)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "failed to append version resource (cat returned ${rc})")
endif()

file(SIZE "${EXE}" exe_size)
file(SIZE "${OUT}" out_size)
math(EXPR expect "${exe_size} + 31 + 4588")   # split.txt=31B, version.res=4588B
if(NOT out_size EQUAL expect)
    message(WARNING "merged size ${out_size} != expected ${expect}")
endif()
message(STATUS "merged: ${OUT} (${out_size} bytes)")
