@import AccountsDomainObjc;
@import AccountsRepositoryObjc;
@import Foundation;

// Signs in and works through every repository operation from Objective-C. Each completion signals a semaphore, so the check reads the results in order.
static void Expect(BOOL condition, NSString *what) {
    if (!condition) {
        fprintf(stderr, "The check failed: %s\n", what.UTF8String);
        exit(EXIT_FAILURE);
    }
}

static void Wait(dispatch_semaphore_t done) {
    Expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0, @"a completion within ten seconds");
}

static ACRUserLoginErrorResult *Login(ACRAuth *auth, NSString *username, NSString *password) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block ACRUserLoginErrorResult *outcome = nil;
    [auth login:username password:password completion:^(ACRUserLoginErrorResult *result, NSError *error) {
        Expect(error == nil, @"a sign-in without a runtime error");
        outcome = result;
        dispatch_semaphore_signal(done);
    }];
    Wait(done);
    return outcome;
}

static int64_t Count(ACRUserRepository *repository) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block int64_t total = -1;
    [repository countWithCompletion:^(int64_t result, NSError *error) {
        Expect(error == nil, @"a count without an error");
        total = result;
        dispatch_semaphore_signal(done);
    }];
    Wait(done);
    return total;
}

static BOOL Exists(ACRUserRepository *repository, int64_t identifier) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block BOOL found = NO;
    [repository exists:identifier completion:^(BOOL result, NSError *error) {
        Expect(error == nil, @"an existence check without an error");
        found = result;
        dispatch_semaphore_signal(done);
    }];
    Wait(done);
    return found;
}

static BOOL Delete(ACRUserRepository *repository, int64_t identifier) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block BOOL removed = NO;
    [repository delete:identifier completion:^(BOOL result, NSError *error) {
        Expect(error == nil, @"a delete without an error");
        removed = result;
        dispatch_semaphore_signal(done);
    }];
    Wait(done);
    return removed;
}

static void DeleteAll(ACRUserRepository *repository) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [repository deleteAllWithCompletion:^(NSError *error) {
        Expect(error == nil, @"clearing without an error");
        dispatch_semaphore_signal(done);
    }];
    Wait(done);
}

static ACDUser *_Nullable FindById(ACRUserRepository *repository, int64_t identifier) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block ACDUser *found = nil;
    [repository findById:identifier completion:^(ACDUser *result, NSError *error) {
        Expect(error == nil, @"a lookup without an error");
        found = result;
        dispatch_semaphore_signal(done);
    }];
    Wait(done);
    return found;
}

static NSArray<ACDUser *> *Users(void (^start)(void (^)(NSArray<ACDUser *> *, NSError *))) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block NSArray<ACDUser *> *users = nil;
    start(^(NSArray<ACDUser *> *result, NSError *error) {
        Expect(error == nil, @"a list without an error");
        users = result;
        dispatch_semaphore_signal(done);
    });
    Wait(done);
    return users;
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        ACRAuth *auth = [ACRAuth createWithError:&error];
        Expect(auth != nil && error == nil, @"a sign-in service");
        ACDUser *ana = [[ACDUser alloc] initWithId:1 name:@"Ana" email:@"ana@example.com" loggedIn:YES status:ACDUserStatusActive];
        ACRUserLoginErrorResult *signedIn = Login(auth, @"ana", @"correct-horse");
        Expect(signedIn.isSuccess && [signedIn.value isEqual:ana], @"the signed in user");
        ACRUserLoginErrorResult *refused = Login(auth, @"ana", @"wrong");
        Expect(!refused.isSuccess && refused.error == ACRLoginErrorInvalidCredentials, @"a wrong password is refused");

        ACRUserRepository *repository = [ACRUserRepository sharedWithError:&error];
        Expect(repository != nil && error == nil, @"the shared repository");
        DeleteAll(repository);
        Expect(Count(repository) == 0, @"an empty repository");
        NSArray<ACDUser *> *saved = Users(^(void (^completion)(NSArray<ACDUser *> *, NSError *)) {
            [repository save:ana completion:^(ACDUser *result, NSError *failure) {
                completion(result == nil ? nil : @[ result ], failure);
            }];
        });
        Expect([saved isEqualToArray:@[ ana ]], @"the saved user");
        NSArray<ACDUser *> *others = @[ [ACDUser makeWithId:2 name:@"Bruno" configure:nil], [[ACDUser alloc] initWithId:3 name:@"Carla" email:@"carla@example.com" loggedIn:NO status:ACDUserStatusBlocked] ];
        Expect([Users(^(void (^completion)(NSArray<ACDUser *> *, NSError *)) { [repository saveAll:others completion:completion]; }) isEqualToArray:others], @"the saved list");
        Expect(Count(repository) == 3, @"three users");
        Expect(Users(^(void (^completion)(NSArray<ACDUser *> *, NSError *)) { [repository findAllWithCompletion:completion]; }).count == 3, @"every user");
        NSArray<ACDUser *> *blocked = Users(^(void (^completion)(NSArray<ACDUser *> *, NSError *)) { [repository findByStatus:ACDUserStatusBlocked completion:completion]; });
        Expect(blocked.count == 1 && [blocked.firstObject.name isEqualToString:@"Carla"], @"the blocked users");
        ACDUser *bruno = [[ACDUser alloc] initWithId:2 name:@"Bruno" email:nil loggedIn:NO status:ACDUserStatusActive];
        Expect([FindById(repository, 2) isEqual:bruno], @"a user found by id with its defaults");
        Expect(FindById(repository, 9) == nil, @"a missing user");
        Expect(Exists(repository, 3), @"an existing user");
        Expect(Delete(repository, 3), @"a removed user");
        Expect(!Delete(repository, 3), @"a user removed twice");
        Expect(!Exists(repository, 3), @"a removed user is gone");
        DeleteAll(repository);
        Expect(Count(repository) == 0, @"a cleared repository");

        // A queue the app owns calls the same objects on one of its threads.
        dispatch_semaphore_t workerDone = dispatch_semaphore_create(0);
        __block int64_t counted = -1;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
            counted = Count(repository);
            dispatch_semaphore_signal(workerDone);
        });
        Wait(workerDone);
        Expect(counted == 0, @"a count from a worker thread");
        printf("Objective-C accounts passed\n");
    }

    return EXIT_SUCCESS;
}
