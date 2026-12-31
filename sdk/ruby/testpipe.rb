# frozen_string_literal: true

require 'fiddle/import'

module TestPipe
  class Error < StandardError
    attr_reader :status

    def initialize(status)
      @status = status
      messages = ['ok', 'invalid input', 'invalid state', 'duplicate', 'capacity exceeded', 'internal error']
      super(messages.fetch(status, 'unexpected SDK error'))
    end
  end

  module Native
    extend Fiddle::Importer

    path = ENV.fetch('TESTPIPE_SDK_LIBRARY')
    raise ArgumentError, 'Expected an absolute TestPipe library path' unless File.absolute_path?(path)

    dlload path
    typealias 'int32_t', 'int'
    typealias 'uint32_t', 'unsigned int'
    extern 'uint32_t tp_v1_version(void)'
    raise LoadError, 'Expected TestPipe ABI version 1' unless tp_v1_version == 1

    extern 'int32_t tp_v1_create(const char*, void**)'
    extern 'void tp_v1_destroy(void*)'
    extern 'int32_t tp_v1_context(void*, const char*, const char*)'
    extern 'int32_t tp_v1_campaign(void*, const char*, const char*)'
    extern 'int32_t tp_v1_result(void*, const char*, const char*, const char*, const char*)'
    extern 'int32_t tp_v1_evidence(void*, const char*, const char*)'
    extern 'int32_t tp_v1_assert_equal(void*, const char*, const char*, const char*)'
    extern 'int32_t tp_v1_assert_true(void*, const char*, int32_t)'
    extern 'int32_t tp_v1_finish(void*, const char**)'
  end
  private_constant :Native

  class Report
    def self.open(project)
      report = new(project)
      begin
        yield report
      ensure
        report.close
      end
    end

    def initialize(project)
      @lock = Mutex.new
      Fiddle::Pointer.malloc(Fiddle::SIZEOF_VOIDP, Fiddle::RUBY_FREE) do |out|
        check(Native.tp_v1_create(text(project), out))
        @handle = out.ptr
        @handle.free = Native['tp_v1_destroy']
      end
    end

    def close
      @lock.synchronize do
        @handle&.call_free
        @handle = nil
      end
    end

    def context(key, value)
      with_handle { |handle| check(Native.tp_v1_context(handle, text(key), text(value))) }
    end

    def campaign(name, revision)
      with_handle { |handle| check(Native.tp_v1_campaign(handle, text(name), text(revision))) }
    end

    def result(target, test, outcome, detail = '')
      with_handle do |handle|
        check(Native.tp_v1_result(handle, text(target), text(test), text(outcome), text(detail)))
      end
    end

    def evidence(label, value)
      with_handle { |handle| check(Native.tp_v1_evidence(handle, text(label), text(value))) }
    end

    def assert_equal(label, expected, actual)
      with_handle do |handle|
        check(Native.tp_v1_assert_equal(handle, text(label), text(expected), text(actual)))
      end
    end

    def assert_true(label, condition)
      raise Error.new(1) unless condition.equal?(true) || condition.equal?(false)

      with_handle do |handle|
        check(Native.tp_v1_assert_true(handle, text(label), condition ? 1 : 0))
      end
    end

    def finish
      with_handle do |handle|
        Fiddle::Pointer.malloc(Fiddle::SIZEOF_VOIDP, Fiddle::RUBY_FREE) do |out|
          check(Native.tp_v1_finish(handle, out))
          out.ptr.to_s.force_encoding(Encoding::UTF_8)
        end
      end
    end

    private

    def initialize_copy(_other)
      raise TypeError, 'TestPipe reports cannot be copied'
    end

    def with_handle
      @lock.synchronize do
        raise Error.new(2) unless @handle

        yield @handle
      end
    end

    def text(value)
      raise Error.new(1) unless value.is_a?(String)

      encoded = value.encode(Encoding::UTF_8)
      raise Error.new(1) unless encoded.valid_encoding? && !encoded.include?("\0")

      encoded
    rescue EncodingError
      raise Error.new(1)
    end

    def check(status)
      raise Error.new(status) unless status.zero?
    end
  end
end
