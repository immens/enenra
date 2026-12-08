file(SHA256 "${CMAKE_CURRENT_LIST_DIR}/vendor/sensirion_gas_index_algorithm.c" sgp4x_c_hash)
file(SHA256 "${CMAKE_CURRENT_LIST_DIR}/vendor/sensirion_gas_index_algorithm.h" sgp4x_h_hash)
if(NOT sgp4x_c_hash STREQUAL "5e0d13fa57c559cd6c30b9e991337768f8c8301ce45fb54823163154af064a63" OR
   NOT sgp4x_h_hash STREQUAL "0ddf72b5678e6ee6f1e7add18a7dfd741bcf99cd07ebe91c225f3aa67de8ae93")
    message(FATAL_ERROR "SGP4x vendor source differs from the reviewed Sensirion revision")
endif()
