# A borrowed library defines only its forwarders, so none of the core's own code is in it.
execute_process(COMMAND "${NM}" -C "${LIBRARY}" OUTPUT_VARIABLE symbols RESULT_VARIABLE result)

if(NOT result EQUAL 0)
    message(FATAL_ERROR "nm failed on ${LIBRARY}")
endif()

if(symbols MATCHES "polyglue::Runtime" OR symbols MATCHES "polyglue::Provider")
    message(FATAL_ERROR "${LIBRARY} holds core code although it was built in the borrowed mode")
endif()

if(NOT symbols MATCHES "polyglue::BorrowedCore")
    message(FATAL_ERROR "${LIBRARY} has no borrowed forwarders")
endif()
