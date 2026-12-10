add_executable(FootnoteExtractorTest
  FootnoteExtractorTest.cpp
  ${REPO_ROOT}/lib/Epub/Epub/FootnoteHtmlExtractor.cpp
  ${REPO_ROOT}/lib/Epub/Epub/htmlEntities.cpp
  ${REPO_ROOT}/lib/expat/xmlparse.c
  ${REPO_ROOT}/lib/expat/xmlrole.c
  ${REPO_ROOT}/lib/expat/xmltok.c
)

target_include_directories(FootnoteExtractorTest PRIVATE
  ${REPO_ROOT}/lib/Epub/Epub
  ${REPO_ROOT}/lib/XmlParserUtils
  ${REPO_ROOT}/lib/expat
)

target_compile_definitions(FootnoteExtractorTest PRIVATE XML_GE=0 XML_CONTEXT_BYTES=0)

target_link_libraries(FootnoteExtractorTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(FootnoteExtractorTest)
