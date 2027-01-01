# frozen_string_literal: true

require_relative 'testpipe'

json = TestPipe::Report.open('Thermal Ω') do |report|
  report.context('os', 'local')
  report.campaign('Smoke', 'rev-1')
  report.result('cpu', 'freeze', 'passed')
  report.evidence('log', '0 °C')
  report.assert_true('cold', true)
  report.result('cpu', 'boil', 'passed')
  report.assert_equal('degrees', '100', '99')
  report.finish
end

puts json
