using FingerprintService.Errors;
using Npgsql;

namespace FingerprintService.Data;

/// <summary>
/// Creates PostgreSQL connections from configuration. By default the service uses
/// the same POSTGRES_* variables as the limen backend, so both share one database.
/// ConnectionStrings:Postgres overrides them. Credentials are never logged.
/// </summary>
public sealed class PostgresConnectionFactory
{
    private readonly string _connectionString;

    public PostgresConnectionFactory(IConfiguration configuration)
    {
        string? explicitValue = configuration.GetConnectionString("Postgres");

        _connectionString = !string.IsNullOrWhiteSpace(explicitValue)
            ? explicitValue
            : FromLimenVariables(configuration);
    }

    public bool IsConfigured => !string.IsNullOrWhiteSpace(_connectionString);

    public NpgsqlConnection CreateConnection()
    {
        if (!IsConfigured)
        {
            throw new ServiceMisconfiguredException(
                "PostgreSQL connection string is not configured. " +
                "Set POSTGRES_HOST, POSTGRES_DB, POSTGRES_USER and POSTGRES_PASSWORD " +
                "(same as limen), or ConnectionStrings__Postgres.");
        }

        return new NpgsqlConnection(_connectionString);
    }

    private static string FromLimenVariables(IConfiguration configuration)
    {
        string? host = configuration["POSTGRES_HOST"];

        if (string.IsNullOrWhiteSpace(host))
        {
            return string.Empty;
        }

        // limen writes libpq names such as "verify-full"; Npgsql uses VerifyFull.
        string sslMode = (configuration["POSTGRES_SSLMODE"] ?? "disable").Replace("-", string.Empty);

        return new NpgsqlConnectionStringBuilder
        {
            Host = host,
            Port = configuration.GetValue("POSTGRES_PORT", 5432),
            Database = configuration["POSTGRES_DB"],
            Username = configuration["POSTGRES_USER"],
            Password = configuration["POSTGRES_PASSWORD"],
            SslMode = Enum.Parse<SslMode>(sslMode, ignoreCase: true),
            Timeout = 5,
            CommandTimeout = 5,
            MaxPoolSize = 20
        }.ConnectionString;
    }
}
