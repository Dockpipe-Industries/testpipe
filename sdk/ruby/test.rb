# frozen_string_literal: true

require 'json'
require_relative 'testpipe'

def expect_status(status)
  yield
  raise "Expected TestPipe status #{status}"
rescue TestPipe::Error => error
  raise unless error.status == status
end

expect_status(1) { TestPipe::Report.new("bad\0project") }
expect_status(1) { TestPipe::Report.new("\xFF") }
expect_status(1) { TestPipe::Report.new('') }
expect_status(4) { TestPipe::Report.new('a' * 4097) }

saved = nil
json = TestPipe::Report.open('Thermal Ω') do |report|
  saved = report
  expect_status(2) { report.evidence('log', 'early') }
  expect_status(1) { report.context('os', "bad\0value") }
  report.context('os', 'local')
  expect_status(3) { report.context('os', 'other') }
  report.campaign('Smoke', 'rev-1')
  expect_status(3) { report.campaign('Other', 'rev-2') }
  expect_status(1) { report.result('cpu', 'freeze', 'bogus') }
  report.result('cpu', 'freeze', 'passed')
  expect_status(3) { report.result('cpu', 'freeze', 'blocked') }
  expect_status(1) { report.assert_true('cold', 1) }
  report.assert_true('cold', false)
  report.assert_equal('equal', 'a', 'a')
  report.evidence('log', '0 °C')
  output = report.finish
  raise 'finish changed' unless report.finish == output

  expect_status(2) { report.evidence('log', 'late') }
  output
end

saved.close
expect_status(2) { saved.finish }
GC.start
report = JSON.parse(json)
raise 'project changed' unless report['project'] == 'Thermal Ω'
raise 'wrong campaign' unless report.dig('context', 'campaign') == 'Smoke'
raise 'missing assertion failure' unless report.dig('results', 0, 'outcome') == 'failed'
raise 'missing evidence' unless report.dig('results', 0, 'evidence', 2, 'text') == '0 °C'
