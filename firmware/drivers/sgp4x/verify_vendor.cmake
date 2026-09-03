file(SHA256 "${CMAKE_CURRENT_LIST_DIR}/vendor/sensirion_gas_index_algorithm.c" sgp4x_c_hash)
file(SHA256 "${CMAKE_CURRENT_LIST_DIR}/vendor/sensirion_gas_index_algorithm.h" sgp4x_h_hash)
if(NOT sgp4x_c_hash STREQUAL "5e0d13fa57c559cd6c30b9e991337768f8c8301ce45fb54823163154af064a63" OR
   NOT sgp4x_h_hash STREQUAL "2ae1d51cbd56aff3b2a287cf567618ffb9466e86b2fe0dab168cdeb7aea4dd8c")
    message(FATAL_ERROR "SGP4x vendor source differs from the reviewed Sensirion revision")
endif()
