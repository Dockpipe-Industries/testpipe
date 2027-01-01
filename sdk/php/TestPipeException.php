<?php

declare(strict_types=1);

namespace TestPipe;

final class TestPipeException extends \RuntimeException
{
    public function __construct(int $status)
    {
        $message = match ($status) {
            1 => 'Invalid input',
            2 => 'Invalid state',
            3 => 'Duplicate entry',
            4 => 'Capacity exceeded',
            5 => 'Internal SDK error',
            default => 'Unexpected TestPipe error',
        };
        parent::__construct($message, $status);
    }
}
