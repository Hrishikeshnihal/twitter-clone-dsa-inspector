export class ApiError extends Error {
  constructor(message, status = 0, isNetwork = false) {
    super(message);
    this.name = "ApiError";
    this.status = status;
    this.isNetwork = isNetwork;
  }
}
