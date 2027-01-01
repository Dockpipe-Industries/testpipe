<?php

declare(strict_types=1);

use TestPipe\Report;
use TestPipe\TestPipeException;

require_once __DIR__ . '/Report.php';

function expectStatus(int $status, callable $operation): void
{
    try {
        $operation();
    } catch (TestPipeException $error) {
        if ($error->getCode() !== $status) {
            throw $error;
        }
        return;
    }
    throw new RuntimeException("Expected TestPipe status $status");
}

expectStatus(1, fn() => new Report("bad\0name"));
expectStatus(1, fn() => new Report("\xFF"));
expectStatus(1, fn() => new Report(''));
expectStatus(4, fn() => new Report(str_repeat('a', 4097)));

$report = new Report('Thermal Ω');
try {
    expectStatus(2, fn() => $report->evidence('log', 'early'));
    expectStatus(1, fn() => $report->context('os', "bad\0value"));
    $report->context('os', 'local');
    expectStatus(3, fn() => $report->context('os', 'other'));
    $report->campaign('Smoke', 'rev-1');
    expectStatus(3, fn() => $report->campaign('Other', 'rev-2'));
    expectStatus(1, fn() => $report->result('cpu', 'freeze', 'bogus'));
    $report->result('cpu', 'freeze', 'passed');
    expectStatus(3, fn() => $report->result('cpu', 'freeze', 'blocked'));
    $report->assertTrue('cold', false);
    $report->assertEqual('equal', 'a', 'a');
    $report->evidence('log', '0 °C');
    $json = $report->finish();
    if ($report->finish() !== $json) {
        throw new RuntimeException('Repeated finish changed the JSON');
    }
    expectStatus(2, fn() => $report->evidence('log', 'late'));
} finally {
    $report->close();
}

$report->close();
expectStatus(2, fn() => $report->finish());
unset($report);
$data = json_decode($json, true, 512, JSON_THROW_ON_ERROR);
if ($data['project'] !== 'Thermal Ω' || $data['context']['campaign'] !== 'Smoke') {
    throw new RuntimeException('Incorrect project or campaign');
}
$row = $data['results'][0];
if ($row['outcome'] !== 'failed' || $row['evidence'][2]['text'] !== '0 °C') {
    throw new RuntimeException('Missing failure or evidence');
}
