<?php
/**
 * nicebooks/isbn 风格的面向对象兼容层，额外提供中文组名字段。
 *
 * 与上游 API 保持一致：Isbn::of() / Isbn10::of() / Isbn13::of()、
 * isValid() / hasValidRegistrationGroup() / to10() / to13() / isEqualTo() /
 * toFormattedString() / getParts() / getRegistrationGroup() / RegistrationGroup::all() / IsbnStats。
 *
 * 唯一增强：RegistrationGroup::$nameZh（以及 getRegistrationGroup()->nameZh）返回中文译名，
 * 原 $name 仍为英文原名，不破坏上游兼容性。
 */

declare(strict_types=1);

namespace Biyuanbo\Isbn;

interface IsbnException extends \Throwable
{
}

final class InvalidIsbnException extends \InvalidArgumentException implements IsbnException
{
    public static function forIsbn(string $isbn): self
    {
        return new self(sprintf('Invalid ISBN: "%s"', $isbn));
    }
}

final class IsbnNotConvertibleException extends \RuntimeException implements IsbnException
{
    public static function forIsbn(string $isbn): self
    {
        return new self(sprintf('ISBN "%s" cannot be converted to ISBN-10', $isbn));
    }
}

final class IsbnNotRecognizedException extends \RuntimeException implements IsbnException
{
    public static function unknownGroup(string $isbn): self
    {
        return new self(sprintf('ISBN "%s" does not belong to a recognized registration group', $isbn));
    }

    public static function unknownRange(string $isbn): self
    {
        return new self(sprintf('ISBN "%s" does not belong to a recognized range', $isbn));
    }
}

final class RegistrationGroup implements \Stringable
{
    public readonly string $prefix;
    public readonly string $identifier;
    /** 英文原名，如 "English language" */
    public readonly string $name;
    /** 新增：中文译名，如 "英语" */
    public readonly string $nameZh;
    public readonly string $code;

    public function __construct(string $prefix, string $identifier, string $name, ?string $nameZh = null)
    {
        $this->prefix = $prefix;
        $this->identifier = $identifier;
        $this->name = $name;
        $this->nameZh = $nameZh ?? \biyuanbo_isbn_group_name_zh($name);
        $this->code = $prefix . '-' . $identifier;
    }

    /** @return list<self> */
    public static function all(): array
    {
        $out = [];
        foreach (\biyuanbo_isbn_groups() as $g) {
            $out[] = new self($g['prefix'], $g['identifier'], $g['name'], $g['name_zh']);
        }
        return $out;
    }

    public function toString(): string
    {
        return $this->code;
    }

    public function __toString(): string
    {
        return $this->toString();
    }

    /** @return array{prefix:string,identifier:string,code:string,name:string,name_zh:string} */
    public function toArray(): array
    {
        return [
            'prefix' => $this->prefix,
            'identifier' => $this->identifier,
            'code' => $this->code,
            'name' => $this->name,
            'name_zh' => $this->nameZh,
        ];
    }
}

abstract class Isbn implements \Stringable
{
    /** @var array<string,mixed> */
    protected array $data;

    /** @param array<string,mixed> $data */
    protected function __construct(array $data)
    {
        $this->data = $data;
    }

    public static function of(string $isbn): self
    {
        $parsed = \biyuanbo_isbn_parse($isbn);
        if ($parsed === null) {
            throw InvalidIsbnException::forIsbn($isbn);
        }
        return $parsed['is10']
            ? new Isbn10($parsed)
            : new Isbn13($parsed);
    }

    abstract public function is10(): bool;

    abstract public function is13(): bool;

    abstract public function isConvertibleTo10(): bool;

    abstract public function to10(): Isbn10;

    abstract public function to13(): Isbn13;

    final public function hasValidRegistrationGroup(): bool
    {
        return (bool)$this->data['valid_registration_group'];
    }

    final public function isValid(): bool
    {
        return (bool)$this->data['valid'];
    }

    final public function getRegistrationGroup(): RegistrationGroup
    {
        $g = $this->data['registration_group'];
        if ($g === null) {
            throw IsbnNotRecognizedException::unknownGroup($this->data['isbn']);
        }
        return new RegistrationGroup($g['prefix'], $g['identifier'], $g['name'], $g['name_zh']);
    }

    final public function getPublisherIdentifier(): string
    {
        if (!$this->hasValidRegistrationGroup()) {
            throw IsbnNotRecognizedException::unknownGroup($this->data['isbn']);
        }
        if (!$this->isValid()) {
            throw IsbnNotRecognizedException::unknownRange($this->data['isbn']);
        }
        return (string)$this->data['publisher_identifier'];
    }

    final public function getTitleIdentifier(): string
    {
        if (!$this->hasValidRegistrationGroup()) {
            throw IsbnNotRecognizedException::unknownGroup($this->data['isbn']);
        }
        if (!$this->isValid()) {
            throw IsbnNotRecognizedException::unknownRange($this->data['isbn']);
        }
        return (string)$this->data['title_identifier'];
    }

    final public function getCheckDigit(): string
    {
        return (string)$this->data['check_digit'];
    }

    /** @return list<string> */
    final public function getParts(): array
    {
        if (!$this->hasValidRegistrationGroup()) {
            throw IsbnNotRecognizedException::unknownGroup($this->data['isbn']);
        }
        if (!$this->isValid()) {
            throw IsbnNotRecognizedException::unknownRange($this->data['isbn']);
        }
        return $this->data['parts'];
    }

    final public function isEqualTo(self $otherIsbn): bool
    {
        return $this->data['isbn13'] === $otherIsbn->data['isbn13'];
    }

    final public function toString(): string
    {
        return (string)$this->data['isbn'];
    }

    final public function toFormattedString(): string
    {
        return (string)$this->data['formatted'];
    }

    final public function __toString(): string
    {
        return $this->toString();
    }

    /** @return array<string,mixed> 完整解析结果（含 registration_group_name_zh 中文字段） */
    final public function toArray(): array
    {
        return $this->data;
    }
}

final class Isbn10 extends Isbn
{
    public static function of(string $isbn): Isbn10
    {
        return parent::of($isbn)->to10();
    }

    public function is10(): bool
    {
        return true;
    }

    public function is13(): bool
    {
        return false;
    }

    public function isConvertibleTo10(): bool
    {
        return true;
    }

    public function to10(): Isbn10
    {
        return $this;
    }

    public function to13(): Isbn13
    {
        $s = \biyuanbo_isbn_to13($this->toString());
        if ($s === null) {
            throw InvalidIsbnException::forIsbn($this->toString());
        }
        return new Isbn13((array)\biyuanbo_isbn_parse($s));
    }
}

final class Isbn13 extends Isbn
{
    public static function of(string $isbn): Isbn13
    {
        return parent::of($isbn)->to13();
    }

    public function is10(): bool
    {
        return false;
    }

    public function is13(): bool
    {
        return true;
    }

    public function isConvertibleTo10(): bool
    {
        return (bool)$this->data['convertible_to10'];
    }

    public function to10(): Isbn10
    {
        $s = \biyuanbo_isbn_to10($this->toString());
        if ($s === null) {
            throw IsbnNotConvertibleException::forIsbn($this->toString());
        }
        return new Isbn10((array)\biyuanbo_isbn_parse($s));
    }

    public function to13(): Isbn13
    {
        return $this;
    }
}

final class IsbnStats
{
    public static function getGroupCount(): int
    {
        return (int)\biyuanbo_isbn_info()['group_count'];
    }

    public static function getValidIsbnCount(): int
    {
        return (int)\biyuanbo_isbn_info()['valid_isbn_count'];
    }
}
