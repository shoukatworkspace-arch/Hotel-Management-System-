@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
cd ..

set PROJECT=%CD%
set RESULTS=%PROJECT%\tests\results

if not exist "%RESULTS%" mkdir "%RESULTS%"
del "%RESULTS%\*.out" 2>nul
del "%RESULTS%\SUMMARY.txt" 2>nul
del "%RESULTS%\ALL.txt" 2>nul
del "%RESULTS%\leak.txt" 2>nul

echo ======================================== > "%RESULTS%\ALL.txt"
echo TEST HARNESS RESULTS >> "%RESULTS%\ALL.txt"
echo ======================================== >> "%RESULTS%\ALL.txt"
echo. >> "%RESULTS%\ALL.txt"

rem ============ MODULE 9 CASES ============
for %%n in (bill_3_nights bill_extra_nights bill_rounding payments_100_230 all_refused room_price_edit corrupted_bills corrupted_payments payments_tmp_block bills_tmp_checkout checkout_corrupted_bills unpaid_no_bill active_cancelled_view rollback_checkin_bookings_tmp rollback_checkin_rooms_tmp m10_search_ali m10_search_no_match m10_search_empty m10_search_31chars m10_search_100chars m10_search_abc_phone m10_search_inactive m10_update_phone_valid m10_update_phone_invalid m10_update_name_valid m10_update_name_J0hn m10_update_name_too_long m10_update_name_empty m10_password_reset_mismatch m10_password_reset_success m10_password_login_new m10_password_login_old_fail m10_confirm_no m10_confirm_100chars m10_corrupted_customers_search m10_corrupted_customers_update m10_corrupted_customers_intact m10_customers_tmp_blocked m10_history_0_bookings m10_history_1_booking m10_history_3_bookings m10_history_other_customer m10_history_corrupted_bookings m10_eof_update_prompt m10_name_change_bill_still_shows m10_delete_customer_blocked m11_occupancy_known m11_occupancy_zero_rooms m11_occupancy_only_maintenance m11_revenue_inside m11_revenue_boundary m11_revenue_outside m11_revenue_end_before_start m11_revenue_invalid_date m11_revenue_367days m11_outstanding m11_booking_stats m11_room_performance m11_corrupt_occupancy m11_corrupt_revenue m11_corrupt_outstanding m11_corrupt_bookingstats m11_corrupt_roomperf m11_eof_revenue m11_revenue_by_method m11_avg_stay_rounding m11_cancel_rate_50 m11_outstanding_fully_paid m11_room_performance_tie m11_eof_reports) do (
    call "%~dp0run_one.bat" %%n
)

rem ============ PASSWORD LEAK CHECK ============
findstr /s /i /m "pass123" "%RESULTS%\*.out" > "%RESULTS%\leak.txt" 2>nul
if not errorlevel 1 (
    echo PASSWORD LEAK >> "%RESULTS%\SUMMARY.txt"
    type "%RESULTS%\leak.txt" >> "%RESULTS%\SUMMARY.txt"
) else (
    echo NO PASSWORD LEAK >> "%RESULTS%\SUMMARY.txt"
)
