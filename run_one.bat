@echo off
setlocal enabledelayedexpansion
set CASENAME=%1
set TESTDIR=%~dp0
set RESULTS=%TESTDIR%results
set DATA=%TESTDIR%..\data
set BASE=%TESTDIR%base
set CASES=%TESTDIR%cases

rem Reset data folder from base
if exist "%DATA%" rmdir /s /q "%DATA%"
mkdir "%DATA%"
xcopy /y /q "%BASE%\*" "%DATA%"

rem Copy case-specific data overrides into data\
if exist "%CASES%\%CASENAME%\data\*" xcopy /y /q "%CASES%\%CASENAME%\data\*" "%DATA%"

rem Create blocking folders from block.txt
if exist "%CASES%\%CASENAME%\block.txt" (
    for /f "usebackq delims=" %%f in ("%CASES%\%CASENAME%\block.txt") do (
        if not "%%f"=="" mkdir "%DATA%\%%f" 2>nul
    )
)

rem Read today.txt
set TODAY=
if exist "%CASES%\%CASENAME%\today.txt" set /p TODAY=<"%CASES%\%CASENAME%\today.txt"

rem --- DATA FILES BEFORE ---
echo --- DATA FILES BEFORE --- >> "%RESULTS%\ALL.txt"
if exist "%DATA%\bookings.txt" (
    echo bookings.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\bookings.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\rooms.txt" (
    echo rooms.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\rooms.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\customers.txt" (
    echo customers.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\customers.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\admin.txt" (
    echo admin.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\admin.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\bills.txt" (
    echo bills.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\bills.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\payments.txt" (
    echo payments.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\payments.txt" >> "%RESULTS%\ALL.txt"
)

rem --- CASE HEADER ---
echo ======================================== >> "%RESULTS%\ALL.txt"
echo CASE: %CASENAME% >> "%RESULTS%\ALL.txt"
echo HOTEL_TODAY=%TODAY% >> "%RESULTS%\ALL.txt"
echo. >> "%RESULTS%\ALL.txt"
echo --- INPUT FILE (%CASENAME%.in.txt) --- >> "%RESULTS%\ALL.txt"
type "%CASES%\%CASENAME%\in.txt" >> "%RESULTS%\ALL.txt"
echo. >> "%RESULTS%\ALL.txt"
echo --- PROGRAM OUTPUT (2>&1) --- >> "%RESULTS%\ALL.txt"

rem --- RUN PROGRAM ---
set HOTEL_TODAY=%TODAY%
hotel.exe < "%CASES%\%CASENAME%\in.txt" > "%RESULTS%\%CASENAME%.out" 2>&1

type "%RESULTS%\%CASENAME%.out" >> "%RESULTS%\ALL.txt"
echo. >> "%RESULTS%\ALL.txt"

rem --- DATA FILES AFTER ---
echo --- DATA FILES AFTER --- >> "%RESULTS%\ALL.txt"
if exist "%DATA%\bookings.txt" (
    echo bookings.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\bookings.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\rooms.txt" (
    echo rooms.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\rooms.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\customers.txt" (
    echo customers.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\customers.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\admin.txt" (
    echo admin.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\admin.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\bills.txt" (
    echo bills.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\bills.txt" >> "%RESULTS%\ALL.txt"
)
if exist "%DATA%\payments.txt" (
    echo payments.txt: >> "%RESULTS%\ALL.txt"
    type "%DATA%\payments.txt" >> "%RESULTS%\ALL.txt"
)
echo. >> "%RESULTS%\ALL.txt"
echo. >> "%RESULTS%\ALL.txt"

rem --- Remove blocking folders ---
if exist "%CASES%\%CASENAME%\block.txt" (
    for /f "usebackq delims=" %%f in ("%CASES%\%CASENAME%\block.txt") do (
        if not "%%f"=="" rmdir "%DATA%\%%f" 2>nul
    )
)

rem --- Check expectations ---
set PASS=1
set MISSING=

if exist "%CASES%\%CASENAME%\exp.txt" (
    for /f "usebackq delims=" %%l in ("%CASES%\%CASENAME%\exp.txt") do (
        if not "%%l"=="" (
            if !PASS!==1 (
                findstr /L /C:"%%l" "%RESULTS%\%CASENAME%.out"
                if errorlevel 1 (
                    set PASS=0
                    set "MISSING=!MISSING! %%l"
                )
            )
        )
    )
)

if exist "%CASES%\%CASENAME%\notexp.txt" (
    for /f "usebackq delims=" %%l in ("%CASES%\%CASENAME%\notexp.txt") do (
        if not "%%l"=="" (
            if !PASS!==1 (
                rem FAIL only when findstr finds the line (errorlevel 0)
                findstr /L /C:"%%l" "%RESULTS%\%CASENAME%.out"
                if not errorlevel 1 (
                    set PASS=0
                    set "MISSING=!MISSING! NOTEXP line found: %%l"
                )
            )
        )
    )
)

if !PASS!==1 (
    echo %CASENAME% ^| PASS >> "%RESULTS%\SUMMARY.txt"
) else (
    echo %CASENAME% ^| FAIL: missing line!MISSING! >> "%RESULTS%\SUMMARY.txt"
)
