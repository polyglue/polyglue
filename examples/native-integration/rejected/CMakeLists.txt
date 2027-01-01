cmake_minimum_required(VERSION 3.25)
project(PolyGlueRejected LANGUAGES C CXX)

# The check of the parent folder names a target or a language that polyglue_add_module must refuse.
include(../generated/support/cmake/polyglue.cmake)
add_library(tally STATIC ../counter.cpp)
polyglue_add_module(${POLYGLUE_TEST_TARGET} ../generated LANGUAGES ${POLYGLUE_TEST_LANGUAGE})
