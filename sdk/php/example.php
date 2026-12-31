<?php

declare(strict_types=1);

use TestPipe\Report;

require_once __DIR__ . '/Report.php';

$report = new Report('Thermal Ω');
try {
    $report->context('os', 'local');
    $report->campaign('Smoke', 'rev-1');
    $report->result('cpu', 'freeze', 'passed');
    $report->evidence('log', '0 °C');
    $report->assertTrue('cold', true);
    $report->result('cpu', 'boil', 'passed');
    $report->assertEqual('degrees', '100', '99');
    $json = $report->finish();
} finally {
    $report->close();
}

echo $json, PHP_EOL;
