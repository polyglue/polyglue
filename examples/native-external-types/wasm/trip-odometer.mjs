// Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
export class TripOdometer {
    constructor(Distance, meters) {
        this.Distance = Distance;
        this.meters = meters;
    }

    add(walked) {
        this.meters += walked.meters;
        return new this.Distance(this.meters);
    }
}
