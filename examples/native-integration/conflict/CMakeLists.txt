cmake_minimum_required(VERSION 3.25)
project(PolyGlueIntegrationConflict LANGUAGES C CXX)

# Two bundles whose support trees differ must not attach to one build, so configuring this project fails.
set(POLYGLUE_FIRST_INTEGRATION_FILE "" CACHE FILEPATH "Integration file of the first bundle")
set(POLYGLUE_SECOND_INTEGRATION_FILE "" CACHE FILEPATH "Integration file of a bundle with another support tree")
include("${POLYGLUE_FIRST_INTEGRATION_FILE}")
include("${POLYGLUE_SECOND_INTEGRATION_FILE}")
