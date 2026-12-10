#!/bin/bash

# set -x
# Define two arrays to store filenames from two lists

TESTCASE_DIR="./test/testcase"
TESTRESULT_DIR="./test/testresult"

testcase_file_list=(
    # $TESTCASE_DIR/tc_ls.txt
    # $TESTCASE_DIR/tc_pwd.txt
    # $TESTCASE_DIR/tc_insmod.txt
    # $TESTCASE_DIR/tc_zone1_start.txt
    # $TESTCASE_DIR/tc_zone1_ls.txt
    $TESTCASE_DIR/tc_zone_list2.txt
    $TESTCASE_DIR/tc_zone_list1.txt
)

testresult_file_list=(
    # $TESTRESULT_DIR/test_ls.txt
    # $TESTRESULT_DIR/test_pwd.txt
    # $TESTRESULT_DIR/test_insmod.txt
    # $TESTRESULT_DIR/test_zone1_start.txt
    # $TESTRESULT_DIR/test_zone1_ls.txt
    $TESTRESULT_DIR/test_zone_list2.txt
    $TESTRESULT_DIR/test_zone_list1.txt
)

testcase_name_list=(
    # ls_out
    # pwd_out
    # insmod_hvisor.ko
    # zone1_start_out
    # zone1_start
    zone_list
    zone1_shutdown
)

# Get the length of the file lists
testcase_file_list_len=${#testcase_file_list[@]}
testresult_file_list_len=${#testresult_file_list[@]}

# Check if the lengths of the two lists are equal
if [ "$testcase_file_list_len" -ne "$testresult_file_list_len" ]; then
    echo "Error: The length of the two file lists is not equal."
    exit 1  # Return error status code 1
fi

fail_count=0
statuses=()
for ((i = 0; i < testcase_file_list_len; i++)); do
    if diff "${testcase_file_list[i]}" "${testresult_file_list[i]}"; then
        statuses+=(PASS)
    else
        statuses+=(FAIL)
        fail_count=$((fail_count + 1))
    fi
done

for i in "${!statuses[@]}"; do
    printf '%s %s %s\n' "${testcase_name_list[i]}" "${testresult_file_list[i]}" "${statuses[i]}"
done

printf "\n%-17s | %-40s | %s\n" "test name" "test result file" "result"
for i in "${!statuses[@]}"; do
    printf "%-17s | %-40s | %s\n" "${testcase_name_list[i]}" "${testresult_file_list[i]}" "${statuses[i]}"
done
printf "\n"

rm -v "$TESTRESULT_DIR"/test_*.txt

# Check if failcount is greater than 0
if [ "$fail_count" -gt 0 ]; then
    echo "Error: Test fail. Exiting script."
    exit 1  # Exit with error, return status code 1
else
    echo "All tests passed. Script is exiting normally."
    exit 0  # Exit normally, return status code 0
fi